#include "dit_refactor.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Internal helpers                                                           */
/* -------------------------------------------------------------------------- */

static int jb_is_ident_char(unsigned char c) {
    return isalnum(c) || c == '_';
}

static int jb_is_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f';
}

static int jb_buf_append(char *out, int32_t out_cap, int32_t *pos, const char *s, size_t len) {
    if (out_cap <= 0 || *pos < 0) {
        return -1;
    }
    if (len > (size_t)(out_cap - 1 - *pos)) {
        return -1;
    }
    if (len > 0) {
        memcpy(out + *pos, s, len);
        *pos += (int32_t)len;
    }
    out[*pos] = '\0';
    return 0;
}

static int jb_buf_append_cstr(char *out, int32_t out_cap, int32_t *pos, const char *s) {
    return jb_buf_append(out, out_cap, pos, s, strlen(s));
}

static int jb_buf_append_char(char *out, int32_t out_cap, int32_t *pos, char c) {
    return jb_buf_append(out, out_cap, pos, &c, 1);
}

static int jb_line_starts_with_word(const char *s, size_t len, const char *word) {
    size_t wlen = strlen(word);
    if (len < wlen) {
        return 0;
    }
    if (memcmp(s, word, wlen) != 0) {
        return 0;
    }
    if (len == wlen) {
        return 1;
    }
    return !jb_is_ident_char((unsigned char)s[wlen]);
}

/* Returns length of line without trailing line comment // ... (simple scan). */
static size_t jb_strip_line_comment(const char *s, size_t len) {
    int in_str = 0;
    int in_chr = 0;
    size_t i;
    for (i = 0; i < len; i++) {
        char c = s[i];
        if (in_str) {
            if (c == '\\' && i + 1 < len) {
                i++;
            } else if (c == '"') {
                in_str = 0;
            }
        } else if (in_chr) {
            if (c == '\\' && i + 1 < len) {
                i++;
            } else if (c == '\'') {
                in_chr = 0;
            }
        } else {
            if (c == '"') {
                in_str = 1;
            } else if (c == '\'') {
                in_chr = 1;
            } else if (c == '/' && i + 1 < len && s[i + 1] == '/') {
                return i;
            }
        }
    }
    return len;
}

static void jb_trim_slice(const char *s, size_t len, const char **out_start, size_t *out_len) {
    size_t start = 0;
    size_t end = len;
    while (start < end && jb_is_space((unsigned char)s[start])) {
        start++;
    }
    while (end > start && jb_is_space((unsigned char)s[end - 1])) {
        end--;
    }
    *out_start = s + start;
    *out_len = end - start;
}

/* Searches for whole-word `needle` within `[hay, hay + hay_len)`. */
static const char *jb_find_whole_word(const char *hay, size_t hay_len, const char *needle, size_t needle_len) {
    size_t i;
    if (needle_len == 0 || hay_len < needle_len) {
        return NULL;
    }
    for (i = 0; i + needle_len <= hay_len; i++) {
        if (memcmp(hay + i, needle, needle_len) != 0) {
            continue;
        }
        if (i > 0 && jb_is_ident_char((unsigned char)hay[i - 1])) {
            continue;
        }
        if (i + needle_len < hay_len && jb_is_ident_char((unsigned char)hay[i + needle_len])) {
            continue;
        }
        return hay + i;
    }
    return NULL;
}

/* Searches for `needle` (not requiring right word boundary, only left boundary). */
static const char *jb_find_symbol(const char *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    size_t i;
    int need_right_boundary;
    if (nlen == 0 || hay_len < nlen) {
        return NULL;
    }
    need_right_boundary = jb_is_ident_char((unsigned char)needle[nlen - 1]);
    for (i = 0; i + nlen <= hay_len; i++) {
        if (memcmp(hay + i, needle, nlen) != 0) {
            continue;
        }
        if (i > 0 && jb_is_ident_char((unsigned char)hay[i - 1])) {
            continue;
        }
        if (need_right_boundary && i + nlen < hay_len && jb_is_ident_char((unsigned char)hay[i + nlen])) {
            continue;
        }
        return hay + i;
    }
    return NULL;
}

/* -------------------------------------------------------------------------- */
/* 1. Dead Code Scan                                                          */
/* -------------------------------------------------------------------------- */

static int jb_is_jump_line(const char *t, size_t len) {
    if (len >= 7 && memcmp(t, "return;", 7) == 0) {
        return 1;
    }
    if (len >= 7 && memcmp(t, "return ", 7) == 0 && t[len - 1] == ';') {
        return 1;
    }
    if (len >= 6 && memcmp(t, "break;", 6) == 0) {
        return 1;
    }
    if (len >= 9 && memcmp(t, "continue;", 9) == 0) {
        return 1;
    }
    return 0;
}

int32_t dit_dead_code_scan(const char *src, int32_t *out_lines, int32_t max_lines) {
    const char *p;
    int32_t line_no = 0;
    int32_t count = 0;
    int after_jump = 0;

    if (!src) {
        return 0;
    }

    p = src;
    while (*p != '\0') {
        const char *line_start = p;
        const char *line_end = p;
        size_t raw_len;
        size_t code_len;
        const char *t;
        size_t tlen;

        while (*line_end != '\0' && *line_end != '\n') {
            line_end++;
        }
        line_no++;
        raw_len = (size_t)(line_end - line_start);
        code_len = jb_strip_line_comment(line_start, raw_len);
        jb_trim_slice(line_start, code_len, &t, &tlen);

        if (tlen > 0) {
            /* Skip standalone block comment lines */
            int is_comment_only = (tlen >= 2 && t[0] == '/' && t[1] == '*') ||
                                  (tlen >= 2 && t[0] == '*' && (t[1] == ' ' || t[1] == '/'));
            if (!is_comment_only) {
                int resets = (t[0] == '}') ||
                             jb_line_starts_with_word(t, tlen, "case") ||
                             (tlen >= 8 && memcmp(t, "default:", 8) == 0) ||
                             (jb_line_starts_with_word(t, tlen, "default") && t[tlen - 1] == ':');

                if (resets) {
                    after_jump = 0;
                } else if (after_jump) {
                    if (out_lines && count < max_lines) {
                        out_lines[count] = line_no;
                    }
                    count++;
                }

                if (jb_is_jump_line(t, tlen)) {
                    after_jump = 1;
                }
            }
        }

        p = (*line_end == '\n') ? (line_end + 1) : line_end;
    }

    return count;
}

/* -------------------------------------------------------------------------- */
/* 2. Nullability Scan                                                        */
/* -------------------------------------------------------------------------- */

#define JB_MAX_NULL_VARS 64
#define JB_MAX_VAR_NAME  64

typedef struct {
    char name[JB_MAX_VAR_NAME];
    int is_null;
} JbNullVar;

static int jb_find_null_var(const JbNullVar *vars, int count, const char *name, size_t len) {
    int i;
    for (i = 0; i < count; i++) {
        if (strlen(vars[i].name) == len && memcmp(vars[i].name, name, len) == 0) {
            return i;
        }
    }
    return -1;
}

static void jb_set_null_var(JbNullVar *vars, int *count, const char *name, size_t len, int is_null) {
    int idx;
    if (len == 0 || len >= JB_MAX_VAR_NAME) {
        return;
    }
    idx = jb_find_null_var(vars, *count, name, len);
    if (idx >= 0) {
        vars[idx].is_null = is_null;
        return;
    }
    if (*count < JB_MAX_NULL_VARS && is_null) {
        memcpy(vars[*count].name, name, len);
        vars[*count].name[len] = '\0';
        vars[*count].is_null = 1;
        (*count)++;
    }
}

static int jb_line_has_null_guard(const char *t, size_t tlen, const char *var, size_t vlen) {
    const char *p = t;
    const char *end = t + tlen;

    while (p < end) {
        const char *hit = jb_find_whole_word(p, (size_t)(end - p), var, vlen);
        if (!hit) {
            break;
        }
        /* Check `<var> != NULL` */
        {
            const char *after = hit + vlen;
            while (after < end && jb_is_space((unsigned char)*after)) {
                after++;
            }
            if ((size_t)(end - after) >= 2 && after[0] == '!' && after[1] == '=') {
                after += 2;
                while (after < end && jb_is_space((unsigned char)*after)) {
                    after++;
                }
                if (jb_line_starts_with_word(after, (size_t)(end - after), "NULL")) {
                    return 1;
                }
            }
        }
        /* Check `if (<var>)` or `if (<var> && ...)` or `if (<var> != ...)` */
        {
            const char *before = hit;
            while (before > t && jb_is_space((unsigned char)before[-1])) {
                before--;
            }
            if (before > t && before[-1] == '(') {
                const char *kw_end = before - 1;
                const char *after = hit + vlen;
                while (kw_end > t && jb_is_space((unsigned char)kw_end[-1])) {
                    kw_end--;
                }
                if ((size_t)(kw_end - t) >= 2 && kw_end[-2] == 'i' && kw_end[-1] == 'f' &&
                    (kw_end - 2 == t || !jb_is_ident_char((unsigned char)kw_end[-3]))) {
                    while (after < end && jb_is_space((unsigned char)*after)) {
                        after++;
                    }
                    if (after < end && (*after == ')' || (*after == '&' && after + 1 < end && after[1] == '&'))) {
                        return 1;
                    }
                }
            }
        }
        p = hit + vlen;
    }

    return 0;
}

static int jb_line_has_deref(const char *t, size_t tlen, const char *var, size_t vlen) {
    const char *p = t;
    const char *end = t + tlen;

    while (p < end) {
        const char *hit = jb_find_whole_word(p, (size_t)(end - p), var, vlen);
        if (!hit) {
            break;
        }
        /* Check `<var>->` */
        if ((size_t)(end - (hit + vlen)) >= 2 && hit[vlen] == '-' && hit[vlen + 1] == '>') {
            return 1;
        }
        /* Check `*<var>` (distinguishing unary dereference from multiplication or declaration) */
        {
            const char *before = hit;
            while (before > t && jb_is_space((unsigned char)before[-1])) {
                before--;
            }
            if (before > t && before[-1] == '*') {
                const char *prev = before - 1;
                while (prev > t && jb_is_space((unsigned char)prev[-1])) {
                    prev--;
                }
                if (prev == t) {
                    return 1;
                }
                if (strchr("([{,;=!&|?:+-*/<>~", prev[-1]) != NULL) {
                    return 1;
                }
                /* Handle keywords like `return *foo` */
                if (jb_is_ident_char((unsigned char)prev[-1])) {
                    const char *kw = prev;
                    while (kw > t && jb_is_ident_char((unsigned char)kw[-1])) {
                        kw--;
                    }
                    size_t klen = (size_t)(prev - kw);
                    if ((klen == 6 && memcmp(kw, "return", 6) == 0) ||
                        (klen == 2 && memcmp(kw, "if", 2) == 0) ||
                        (klen == 5 && memcmp(kw, "while", 5) == 0)) {
                        return 1;
                    }
                }
            }
        }
        p = hit + vlen;
    }

    return 0;
}

int32_t dit_nullability_scan(const char *src, int32_t *out_lines, int32_t max_lines) {
    JbNullVar vars[JB_MAX_NULL_VARS];
    int var_count = 0;
    const char *p;
    int32_t line_no = 0;
    int32_t flagged = 0;

    if (!src) {
        return 0;
    }

    p = src;
    while (*p != '\0') {
        const char *line_start = p;
        const char *line_end = p;
        size_t raw_len;
        size_t code_len;
        const char *t;
        size_t tlen;
        int line_flagged = 0;
        int assigned_null_this_line = 0;
        char assigned_name[JB_MAX_VAR_NAME];
        size_t assigned_len = 0;
        int i;

        while (*line_end != '\0' && *line_end != '\n') {
            line_end++;
        }
        line_no++;
        raw_len = (size_t)(line_end - line_start);
        code_len = jb_strip_line_comment(line_start, raw_len);
        jb_trim_slice(line_start, code_len, &t, &tlen);

        if (tlen > 0) {
            /* 1. Check for null guard on currently tracked vars before deref check */
            for (i = 0; i < var_count; i++) {
                if (vars[i].is_null) {
                    if (jb_line_has_null_guard(t, tlen, vars[i].name, strlen(vars[i].name))) {
                        vars[i].is_null = 0;
                    }
                }
            }

            /* 2. Check for simple assignment `var = NULL;` or `var = <non-null>;` */
            for (i = 0; (size_t)i < tlen; i++) {
                if (t[i] != '=') {
                    continue;
                }
                if ((i > 0 && (t[i - 1] == '=' || t[i - 1] == '!' || t[i - 1] == '<' || t[i - 1] == '>')) ||
                    ((size_t)(i + 1) < tlen && t[i + 1] == '=')) {
                    continue;
                }
                {
                    const char *lhs_end = t + i;
                    const char *lhs_start;
                    const char *rhs = t + i + 1;
                    size_t rhs_len = tlen - (size_t)(i + 1);
                    const char *rtrim;
                    size_t rtrim_len;
                    size_t vlen;

                    while (lhs_end > t && jb_is_space((unsigned char)lhs_end[-1])) {
                        lhs_end--;
                    }
                    lhs_start = lhs_end;
                    while (lhs_start > t && jb_is_ident_char((unsigned char)lhs_start[-1])) {
                        lhs_start--;
                    }
                    vlen = (size_t)(lhs_end - lhs_start);
                    jb_trim_slice(rhs, rhs_len, &rtrim, &rtrim_len);

                    if (vlen > 0 && vlen < JB_MAX_VAR_NAME) {
                        const char *pre_lhs = lhs_start;
                        int is_deref_lhs;
                        int rhs_is_null;
                        while (pre_lhs > t && jb_is_space((unsigned char)pre_lhs[-1])) {
                            pre_lhs--;
                        }
                        is_deref_lhs = (pre_lhs > t && pre_lhs[-1] == '*' &&
                                        (pre_lhs - 1 == t ||
                                         strchr("([{,;=!&|?:+-*/<>~", pre_lhs[-2]) != NULL));
                        rhs_is_null = (rtrim_len == 5 && memcmp(rtrim, "NULL;", 5) == 0) ||
                                      (rtrim_len >= 4 && memcmp(rtrim, "NULL", 4) == 0 &&
                                       (rtrim_len == 4 || jb_is_space((unsigned char)rtrim[4])));
                        if (!is_deref_lhs) {
                            if (rhs_is_null) {
                                jb_set_null_var(vars, &var_count, lhs_start, vlen, 1);
                                assigned_null_this_line = 1;
                                memcpy(assigned_name, lhs_start, vlen);
                                assigned_name[vlen] = '\0';
                                assigned_len = vlen;
                            } else {
                                /* Reassigned to non-NULL expression */
                                int existing = jb_find_null_var(vars, var_count, lhs_start, vlen);
                                if (existing >= 0) {
                                    vars[existing].is_null = 0;
                                }
                            }
                        }
                    }
                }
                break;
            }

            /* 3. Check for dereferences of tracked nullable variables */
            for (i = 0; i < var_count; i++) {
                size_t vlen;
                if (!vars[i].is_null) {
                    continue;
                }
                vlen = strlen(vars[i].name);
                if (assigned_null_this_line && vlen == assigned_len &&
                    memcmp(vars[i].name, assigned_name, vlen) == 0) {
                    continue;
                }
                if (jb_line_has_deref(t, tlen, vars[i].name, vlen)) {
                    line_flagged = 1;
                    break;
                }
            }

            if (line_flagged) {
                if (out_lines && flagged < max_lines) {
                    out_lines[flagged] = line_no;
                }
                flagged++;
            }
        }

        p = (*line_end == '\n') ? (line_end + 1) : line_end;
    }

    return flagged;
}

/* -------------------------------------------------------------------------- */
/* 3. Change Signature                                                        */
/* -------------------------------------------------------------------------- */

int32_t dit_change_signature(const char *src,
                                const char *fn_name,
                                const char *new_params,
                                char *out,
                                int32_t out_cap) {
    size_t src_len;
    size_t fn_len;
    const char *p;
    const char *open_paren = NULL;
    const char *close_paren = NULL;
    int depth;
    int32_t pos = 0;

    if (!src || !fn_name || !new_params || !out || out_cap <= 0) {
        return -1;
    }
    fn_len = strlen(fn_name);
    if (fn_len == 0) {
        return -1;
    }
    src_len = strlen(src);

    p = src;
    while (p < src + src_len) {
        const char *hit = jb_find_whole_word(p, (size_t)((src + src_len) - p), fn_name, fn_len);
        if (!hit) {
            break;
        }
        if (hit[fn_len] == '(') {
            open_paren = hit + fn_len;
            break;
        }
        p = hit + fn_len;
    }

    if (!open_paren) {
        return -1;
    }

    depth = 1;
    p = open_paren + 1;
    while (*p != '\0' && depth > 0) {
        if (*p == '(') {
            depth++;
        } else if (*p == ')') {
            depth--;
            if (depth == 0) {
                close_paren = p;
                break;
            }
        }
        p++;
    }

    if (!close_paren) {
        return -1;
    }

    if (jb_buf_append(out, out_cap, &pos, src, (size_t)((open_paren + 1) - src)) < 0 ||
        jb_buf_append_cstr(out, out_cap, &pos, new_params) < 0 ||
        jb_buf_append_cstr(out, out_cap, &pos, close_paren) < 0) {
        return -1;
    }

    return pos;
}

/* -------------------------------------------------------------------------- */
/* 4. Extract Interface                                                       */
/* -------------------------------------------------------------------------- */

static int jb_is_control_keyword(const char *t, size_t len) {
    return jb_line_starts_with_word(t, len, "if") ||
           jb_line_starts_with_word(t, len, "for") ||
           jb_line_starts_with_word(t, len, "while") ||
           jb_line_starts_with_word(t, len, "switch") ||
           jb_line_starts_with_word(t, len, "else") ||
           jb_line_starts_with_word(t, len, "do");
}

int32_t dit_extract_interface(const char *src,
                                 const char *iface_name,
                                 char *out,
                                 int32_t out_cap) {
    const char *p;
    int32_t pos = 0;

    if (!src || !iface_name || iface_name[0] == '\0' || !out || out_cap <= 0) {
        return -1;
    }

    if (jb_buf_append_cstr(out, out_cap, &pos, "interface ") < 0 ||
        jb_buf_append_cstr(out, out_cap, &pos, iface_name) < 0 ||
        jb_buf_append_cstr(out, out_cap, &pos, " {\n") < 0) {
        return -1;
    }

    p = src;
    while (*p != '\0') {
        const char *line_start = p;
        const char *line_end = p;
        size_t raw_len;
        size_t code_len;
        const char *t;
        size_t tlen;

        while (*line_end != '\0' && *line_end != '\n') {
            line_end++;
        }
        raw_len = (size_t)(line_end - line_start);
        code_len = jb_strip_line_comment(line_start, raw_len);
        jb_trim_slice(line_start, code_len, &t, &tlen);

        if (tlen > 0 && !jb_is_control_keyword(t, tlen)) {
            const char *open_p = (const char *)memchr(t, '(', tlen);
            if (open_p) {
                const char *q = open_p + 1;
                const char *end = t + tlen;
                const char *close_p = NULL;
                int depth = 1;
                while (q < end && depth > 0) {
                    if (*q == '(') {
                        depth++;
                    } else if (*q == ')') {
                        depth--;
                        if (depth == 0) {
                            close_p = q;
                            break;
                        }
                    }
                    q++;
                }
                if (close_p) {
                    const char *after = close_p + 1;
                    while (after < end && jb_is_space((unsigned char)*after)) {
                        after++;
                    }
                    if (after < end && *after == '{') {
                        const char *sig;
                        size_t sig_len;
                        jb_trim_slice(t, (size_t)((close_p + 1) - t), &sig, &sig_len);
                        if (sig_len > 0) {
                            if (jb_buf_append_cstr(out, out_cap, &pos, "    ") < 0 ||
                                jb_buf_append(out, out_cap, &pos, sig, sig_len) < 0 ||
                                jb_buf_append_cstr(out, out_cap, &pos, ";\n") < 0) {
                                return -1;
                            }
                        }
                    }
                }
            }
        }

        p = (*line_end == '\n') ? (line_end + 1) : line_end;
    }

    if (jb_buf_append_cstr(out, out_cap, &pos, "}\n") < 0) {
        return -1;
    }

    return pos;
}

/* -------------------------------------------------------------------------- */
/* 5. Inline Variable                                                         */
/* -------------------------------------------------------------------------- */

int32_t dit_inline_var(const char *src,
                          const char *var_name,
                          char *out,
                          int32_t out_cap) {
    size_t vlen;
    const char *p;
    const char *decl_line_start = NULL;
    const char *decl_line_after = NULL;
    const char *expr_start = NULL;
    size_t expr_len = 0;
    int32_t pos = 0;

    if (!src || !var_name || var_name[0] == '\0' || !out || out_cap <= 0) {
        return -1;
    }
    vlen = strlen(var_name);

    p = src;
    while (*p != '\0') {
        const char *line_start = p;
        const char *line_end = p;
        size_t raw_len;
        size_t code_len;
        const char *t;
        size_t tlen;
        const char *hit;

        while (*line_end != '\0' && *line_end != '\n') {
            line_end++;
        }
        raw_len = (size_t)(line_end - line_start);
        code_len = jb_strip_line_comment(line_start, raw_len);
        jb_trim_slice(line_start, code_len, &t, &tlen);

        hit = jb_find_whole_word(t, tlen, var_name, vlen);
        if (hit) {
            const char *after = hit + vlen;
            const char *end = t + tlen;
            while (after < end && jb_is_space((unsigned char)*after)) {
                after++;
            }
            if (after < end && *after == '=' && (after + 1 >= end || after[1] != '=')) {
                const char *rhs = after + 1;
                const char *semi = (const char *)memchr(rhs, ';', (size_t)(end - rhs));
                if (semi) {
                    const char *e;
                    size_t elen;
                    jb_trim_slice(rhs, (size_t)(semi - rhs), &e, &elen);
                    if (elen > 0) {
                        decl_line_start = line_start;
                        decl_line_after = (*line_end == '\n') ? (line_end + 1) : line_end;
                        expr_start = e;
                        expr_len = elen;
                        break;
                    }
                }
            }
        }

        p = (*line_end == '\n') ? (line_end + 1) : line_end;
    }

    if (!decl_line_start) {
        return -1;
    }

    /* Copy everything before the stripped declaration line */
    if (jb_buf_append(out, out_cap, &pos, src, (size_t)(decl_line_start - src)) < 0) {
        return -1;
    }

    /* Copy everything after, replacing whole-word var_name with (expr) */
    p = decl_line_after;
    while (*p != '\0') {
        const char *hit = jb_find_whole_word(p, strlen(p), var_name, vlen);
        if (!hit) {
            if (jb_buf_append_cstr(out, out_cap, &pos, p) < 0) {
                return -1;
            }
            break;
        }
        if (jb_buf_append(out, out_cap, &pos, p, (size_t)(hit - p)) < 0 ||
            jb_buf_append_char(out, out_cap, &pos, '(') < 0 ||
            jb_buf_append(out, out_cap, &pos, expr_start, expr_len) < 0 ||
            jb_buf_append_char(out, out_cap, &pos, ')') < 0) {
            return -1;
        }
        p = hit + vlen;
    }

    out[pos] = '\0';
    return pos;
}

/* -------------------------------------------------------------------------- */
/* 6. Structural Search & Replace (SSR)                                       */
/* -------------------------------------------------------------------------- */

#define JB_SSR_MAX_TOKENS 32
#define JB_SSR_MAX_VARS   16

typedef struct {
    int is_var;
    const char *text;
    size_t len;
} JbSsrToken;

typedef struct {
    const char *name;
    size_t name_len;
    const char *val;
    size_t val_len;
} JbSsrBinding;

static int jb_ssr_tokenize(const char *pattern, JbSsrToken *toks, int max_toks) {
    int n = 0;
    const char *p = pattern;

    while (*p != '\0') {
        if (n >= max_toks) {
            return -1;
        }
        if (*p == '$') {
            const char *q = p + 1;
            while (*q != '\0' && jb_is_ident_char((unsigned char)*q)) {
                q++;
            }
            if (q > p + 1 && *q == '$') {
                toks[n].is_var = 1;
                toks[n].text = p + 1;
                toks[n].len = (size_t)(q - (p + 1));
                n++;
                p = q + 1;
                continue;
            }
        }
        /* Literal chunk up to next valid $VAR$ */
        {
            const char *start = p;
            p++;
            while (*p != '\0') {
                if (*p == '$') {
                    const char *q = p + 1;
                    while (*q != '\0' && jb_is_ident_char((unsigned char)*q)) {
                        q++;
                    }
                    if (q > p + 1 && *q == '$') {
                        break;
                    }
                }
                p++;
            }
            toks[n].is_var = 0;
            toks[n].text = start;
            toks[n].len = (size_t)(p - start);
            n++;
        }
    }
    return n;
}

static int jb_ssr_find_binding(const JbSsrBinding *binds, int count, const char *name, size_t len) {
    int i;
    for (i = 0; i < count; i++) {
        if (binds[i].name_len == len && memcmp(binds[i].name, name, len) == 0) {
            return i;
        }
    }
    return -1;
}

static int jb_ssr_match_from(const char *s,
                             const JbSsrToken *toks,
                             int ntoks,
                             int ti,
                             JbSsrBinding *binds,
                             int *nbinds,
                             const char **out_end) {
    if (ti == ntoks) {
        *out_end = s;
        return 1;
    }

    if (!toks[ti].is_var) {
        if (strncmp(s, toks[ti].text, toks[ti].len) != 0) {
            return 0;
        }
        return jb_ssr_match_from(s + toks[ti].len, toks, ntoks, ti + 1, binds, nbinds, out_end);
    }

    /* Metavariable capture: respect balanced delimiters when searching for next literal */
    {
        const char *q = s;
        int paren = 0;
        int bracket = 0;
        int brace = 0;
        int in_str = 0;
        int in_chr = 0;

        if (ti + 1 == ntoks) {
            /* Last token: consume identifier / non-delimiter expression */
            while (*q != '\0' && (jb_is_ident_char((unsigned char)*q) || *q == '.')) {
                q++;
            }
            if (q == s) {
                return 0;
            }
            {
                int saved = *nbinds;
                int existing = jb_ssr_find_binding(binds, saved, toks[ti].text, toks[ti].len);
                size_t cap_len = (size_t)(q - s);
                if (existing >= 0) {
                    if (binds[existing].val_len != cap_len || memcmp(binds[existing].val, s, cap_len) != 0) {
                        return 0;
                    }
                } else {
                    if (saved >= JB_SSR_MAX_VARS) {
                        return 0;
                    }
                    binds[saved].name = toks[ti].text;
                    binds[saved].name_len = toks[ti].len;
                    binds[saved].val = s;
                    binds[saved].val_len = cap_len;
                    *nbinds = saved + 1;
                }
                *out_end = q;
                return 1;
            }
        }

        while (*q != '\0') {
            if (!in_str && !in_chr && paren == 0 && bracket == 0 && brace == 0 && q > s) {
                if (!toks[ti + 1].is_var && strncmp(q, toks[ti + 1].text, toks[ti + 1].len) == 0) {
                    int saved = *nbinds;
                    int existing = jb_ssr_find_binding(binds, saved, toks[ti].text, toks[ti].len);
                    size_t cap_len = (size_t)(q - s);
                    if (existing >= 0) {
                        if (binds[existing].val_len != cap_len || memcmp(binds[existing].val, s, cap_len) != 0) {
                            goto advance;
                        }
                    } else {
                        if (saved >= JB_SSR_MAX_VARS) {
                            return 0;
                        }
                        binds[saved].name = toks[ti].text;
                        binds[saved].name_len = toks[ti].len;
                        binds[saved].val = s;
                        binds[saved].val_len = cap_len;
                        *nbinds = saved + 1;
                    }
                    if (jb_ssr_match_from(q, toks, ntoks, ti + 1, binds, nbinds, out_end)) {
                        return 1;
                    }
                    *nbinds = saved;
                }
            }

        advance:
            if (in_str) {
                if (*q == '\\' && q[1] != '\0') {
                    q++;
                } else if (*q == '"') {
                    in_str = 0;
                }
            } else if (in_chr) {
                if (*q == '\\' && q[1] != '\0') {
                    q++;
                } else if (*q == '\'') {
                    in_chr = 0;
                }
            } else {
                if (*q == '"') {
                    in_str = 1;
                } else if (*q == '\'') {
                    in_chr = 1;
                } else if (*q == '(') {
                    paren++;
                } else if (*q == ')') {
                    if (paren == 0) {
                        break;
                    }
                    paren--;
                } else if (*q == '[') {
                    bracket++;
                } else if (*q == ']') {
                    if (bracket == 0) {
                        break;
                    }
                    bracket--;
                } else if (*q == '{') {
                    brace++;
                } else if (*q == '}') {
                    if (brace == 0) {
                        break;
                    }
                    brace--;
                } else if (*q == '\n' && paren == 0 && bracket == 0 && brace == 0) {
                    break;
                }
            }
            q++;
        }
    }

    return 0;
}

static int jb_ssr_emit_replacement(const char *replacement,
                                   const JbSsrBinding *binds,
                                   int nbinds,
                                   char *out,
                                   int32_t out_cap,
                                   int32_t *pos) {
    const char *p = replacement;
    while (*p != '\0') {
        if (*p == '$') {
            const char *q = p + 1;
            while (*q != '\0' && jb_is_ident_char((unsigned char)*q)) {
                q++;
            }
            if (q > p + 1 && *q == '$') {
                int idx = jb_ssr_find_binding(binds, nbinds, p + 1, (size_t)(q - (p + 1)));
                if (idx >= 0) {
                    if (jb_buf_append(out, out_cap, pos, binds[idx].val, binds[idx].val_len) < 0) {
                        return -1;
                    }
                    p = q + 1;
                    continue;
                }
            }
        }
        if (jb_buf_append_char(out, out_cap, pos, *p) < 0) {
            return -1;
        }
        p++;
    }
    return 0;
}

int32_t dit_ssr_replace(const char *src,
                           const char *pattern,
                           const char *replacement,
                           char *out,
                           int32_t out_cap) {
    JbSsrToken toks[JB_SSR_MAX_TOKENS];
    int ntoks;
    const char *p;
    int32_t pos = 0;

    if (!src || !pattern || pattern[0] == '\0' || !replacement || !out || out_cap <= 0) {
        return -1;
    }

    ntoks = jb_ssr_tokenize(pattern, toks, JB_SSR_MAX_TOKENS);
    if (ntoks <= 0) {
        return -1;
    }

    p = src;
    out[0] = '\0';
    while (*p != '\0') {
        JbSsrBinding binds[JB_SSR_MAX_VARS];
        int nbinds = 0;
        const char *match_end = NULL;

        if (jb_ssr_match_from(p, toks, ntoks, 0, binds, &nbinds, &match_end) && match_end > p) {
            if (jb_ssr_emit_replacement(replacement, binds, nbinds, out, out_cap, &pos) < 0) {
                return -1;
            }
            p = match_end;
        } else {
            if (jb_buf_append_char(out, out_cap, &pos, *p) < 0) {
                return -1;
            }
            p++;
        }
    }

    return pos;
}

/* -------------------------------------------------------------------------- */
/* 7. Auto-Import Finder                                                      */
/* -------------------------------------------------------------------------- */

int32_t dit_find_missing_import(const char *src, char *out_import, int32_t out_cap) {
    static const struct {
        const char *symbol;
        const char *header_check;
        const char *directive;
    } kRules[] = {
        { "printf(",  "<stdio.h>",     "#include <stdio.h>"  },
        { "malloc(",  "<stdlib.h>",    "#include <stdlib.h>" },
        { "strlen(",  "<string.h>",    "#include <string.h>" },
        { "int32_t",  "<stdint.h>",    "#include <stdint.h>" },
        { "buf_new",  "src/buffer.dt", "u src/buffer.dt"     },
        { "tabs_new", "src/tabs.dt",   "u src/tabs.dt"       }
    };
    size_t src_len;
    size_t i;

    if (!src || !out_import || out_cap <= 0) {
        return -1;
    }

    src_len = strlen(src);
    for (i = 0; i < sizeof(kRules) / sizeof(kRules[0]); i++) {
        if (jb_find_symbol(src, src_len, kRules[i].symbol) != NULL &&
            strstr(src, kRules[i].header_check) == NULL) {
            size_t dlen = strlen(kRules[i].directive);
            if (dlen + 1 > (size_t)out_cap) {
                return -1;
            }
            memcpy(out_import, kRules[i].directive, dlen + 1);
            return 1;
        }
    }

    return 0;
}

/* -------------------------------------------------------------------------- */
/* 8. Postfix Completion Expander                                             */
/* -------------------------------------------------------------------------- */

int32_t dit_postfix_expand(const char *expr_with_suffix, char *out, int32_t out_cap) {
    const char *trimmed;
    size_t tlen;
    const char *dot;
    const char *expr;
    size_t expr_len;
    const char *suffix;
    size_t suffix_len;
    int32_t pos = 0;

    if (!expr_with_suffix || !out || out_cap <= 0) {
        return -1;
    }

    jb_trim_slice(expr_with_suffix, strlen(expr_with_suffix), &trimmed, &tlen);
    if (tlen == 0) {
        return 0;
    }

    dot = NULL;
    {
        size_t i;
        for (i = tlen; i > 0; i--) {
            if (trimmed[i - 1] == '.') {
                dot = trimmed + (i - 1);
                break;
            }
        }
    }
    if (!dot || dot == trimmed) {
        return 0;
    }

    expr = trimmed;
    expr_len = (size_t)(dot - trimmed);
    suffix = dot + 1;
    suffix_len = (size_t)((trimmed + tlen) - suffix);

    if (suffix_len == 2 && memcmp(suffix, "if", 2) == 0) {
        if (jb_buf_append_cstr(out, out_cap, &pos, "if (") < 0 ||
            jb_buf_append(out, out_cap, &pos, expr, expr_len) < 0 ||
            jb_buf_append_cstr(out, out_cap, &pos, ") { }") < 0) {
            return -1;
        }
        return pos;
    }

    if (suffix_len == 3 && memcmp(suffix, "for", 3) == 0) {
        if (jb_buf_append_cstr(out, out_cap, &pos, "for (int i = 0; i < ") < 0 ||
            jb_buf_append(out, out_cap, &pos, expr, expr_len) < 0 ||
            jb_buf_append_cstr(out, out_cap, &pos, "_len; i++) { }") < 0) {
            return -1;
        }
        return pos;
    }

    if (suffix_len == 3 && memcmp(suffix, "ret", 3) == 0) {
        if (jb_buf_append_cstr(out, out_cap, &pos, "return ") < 0 ||
            jb_buf_append(out, out_cap, &pos, expr, expr_len) < 0 ||
            jb_buf_append_char(out, out_cap, &pos, ';') < 0) {
            return -1;
        }
        return pos;
    }

    if (suffix_len == 7 && memcmp(suffix, "notnull", 7) == 0) {
        if (jb_buf_append_cstr(out, out_cap, &pos, "if (") < 0 ||
            jb_buf_append(out, out_cap, &pos, expr, expr_len) < 0 ||
            jb_buf_append_cstr(out, out_cap, &pos, " != NULL) { }") < 0) {
            return -1;
        }
        return pos;
    }

    if (suffix_len == 3 && memcmp(suffix, "log", 3) == 0) {
        if (jb_buf_append_cstr(out, out_cap, &pos, "printf(\"%s\\n\", ") < 0 ||
            jb_buf_append(out, out_cap, &pos, expr, expr_len) < 0 ||
            jb_buf_append_cstr(out, out_cap, &pos, ");") < 0) {
            return -1;
        }
        return pos;
    }

    return 0;
}
