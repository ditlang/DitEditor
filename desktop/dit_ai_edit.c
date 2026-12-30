#include "dit_ai_edit.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * Internal helpers
 * ============================================================================ */

typedef struct {
    const char *ptr;
    int32_t len;
} DitLineView;

typedef struct {
    char *buf;
    int32_t cap;
    int32_t len;
    int32_t overflow;
} DitBufWriter;

static void bw_init(DitBufWriter *bw, char *buf, int32_t cap) {
    bw->buf = buf;
    bw->cap = cap;
    bw->len = 0;
    bw->overflow = 0;
    if (buf != NULL && cap > 0) {
        buf[0] = '\0';
    }
}

static int bw_append_mem(DitBufWriter *bw, const char *s, int32_t n) {
    if (bw->overflow || n < 0) {
        bw->overflow = 1;
        return -1;
    }
    if (n > bw->cap - 1 - bw->len) {
        bw->overflow = 1;
        return -1;
    }
    if (n > 0) {
        memcpy(bw->buf + bw->len, s, (size_t)n);
        bw->len += n;
    }
    bw->buf[bw->len] = '\0';
    return 0;
}

static int bw_append_str(DitBufWriter *bw, const char *s) {
    return bw_append_mem(bw, s, (int32_t)strlen(s));
}

static int bw_append_char(DitBufWriter *bw, char c) {
    return bw_append_mem(bw, &c, 1);
}

static const char *find_ci_substr(const char *hay,
                                  int32_t hay_len,
                                  const char *needle) {
    int32_t nlen = (int32_t)strlen(needle);
    int32_t i, j;
    if (nlen == 0) {
        return hay;
    }
    if (hay_len < nlen) {
        return NULL;
    }
    for (i = 0; i <= hay_len - nlen; ++i) {
        for (j = 0; j < nlen; ++j) {
            if (tolower((unsigned char)hay[i + j]) !=
                tolower((unsigned char)needle[j])) {
                break;
            }
        }
        if (j == nlen) {
            return hay + i;
        }
    }
    return NULL;
}

static int is_ident_char(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

static int line_eq(const DitLineView *a, const DitLineView *b) {
    if (a->len != b->len) {
        return 0;
    }
    if (a->len == 0) {
        return 1;
    }
    return memcmp(a->ptr, b->ptr, (size_t)a->len) == 0;
}

static int split_lines(const char *src,
                       DitLineView **out_lines,
                       int32_t *out_count) {
    int32_t count = 0;
    int32_t cap = 0;
    DitLineView *lines = NULL;
    const char *p = src;

    *out_lines = NULL;
    *out_count = 0;

    if (src[0] == '\0') {
        return 0;
    }

    while (*p != '\0') {
        const char *start = p;
        const char *nl = strchr(p, '\n');
        int32_t len;
        if (nl != NULL) {
            len = (int32_t)(nl - start);
            p = nl + 1;
        } else {
            len = (int32_t)strlen(start);
            p = start + len;
        }
        if (len > 0 && start[len - 1] == '\r') {
            len--;
        }
        if (count == cap) {
            int32_t new_cap = (cap == 0) ? 16 : cap * 2;
            DitLineView *tmp = (DitLineView *)realloc(
                lines, (size_t)new_cap * sizeof(DitLineView));
            if (tmp == NULL) {
                free(lines);
                return -1;
            }
            lines = tmp;
            cap = new_cap;
        }
        lines[count].ptr = start;
        lines[count].len = len;
        count++;
    }

    *out_lines = lines;
    *out_count = count;
    return 0;
}

static int32_t leading_indent_len(const DitLineView *line) {
    int32_t i = 0;
    while (i < line->len && (line->ptr[i] == ' ' || line->ptr[i] == '\t')) {
        i++;
    }
    return i;
}

static int32_t trimmed_end_len(const DitLineView *line) {
    int32_t end = line->len;
    while (end > 0 &&
           (line->ptr[end - 1] == ' ' || line->ptr[end - 1] == '\t')) {
        end--;
    }
    return end;
}

static int starts_with_keyword_ci(const char *s, int32_t len, const char *kw) {
    int32_t klen = (int32_t)strlen(kw);
    int32_t i;
    if (len < klen) {
        return 0;
    }
    for (i = 0; i < klen; ++i) {
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)kw[i])) {
            return 0;
        }
    }
    if (len > klen && is_ident_char(s[klen])) {
        return 0;
    }
    return 1;
}

static int is_func_declaration(const DitLineView *line, int32_t *out_sig_end) {
    int32_t indent = leading_indent_len(line);
    int32_t end = trimmed_end_len(line);
    const char *s = line->ptr + indent;
    int32_t slen = end - indent;
    const char *paren;
    int32_t before_paren;
    int32_t has_space_before_name = 0;
    int32_t i;

    if (slen < 6) {
        return 0;
    }
    /* Skip comments and preprocessor lines */
    if ((s[0] == '/' && s[1] == '/') || (s[0] == '/' && s[1] == '*') ||
        s[0] == '#') {
        return 0;
    }
    /* Must end with ");" */
    if (s[slen - 2] != ')' || s[slen - 1] != ';') {
        return 0;
    }
    /* Exclude control statements / returns */
    if (starts_with_keyword_ci(s, slen, "return") ||
        starts_with_keyword_ci(s, slen, "if") ||
        starts_with_keyword_ci(s, slen, "for") ||
        starts_with_keyword_ci(s, slen, "while") ||
        starts_with_keyword_ci(s, slen, "switch")) {
        return 0;
    }
    paren = (const char *)memchr(s, '(', (size_t)slen);
    if (paren == NULL) {
        return 0;
    }
    before_paren = (int32_t)(paren - s);
    /* Trim whitespace between function name and '(' */
    while (before_paren > 0 &&
           (s[before_paren - 1] == ' ' || s[before_paren - 1] == '\t')) {
        before_paren--;
    }
    if (before_paren < 3) {
        return 0;
    }
    /* Walk back over function name */
    i = before_paren;
    while (i > 0 && is_ident_char(s[i - 1])) {
        i--;
    }
    /* There must be a return type / fn keyword before the name */
    if (i == 0 || i == before_paren) {
        return 0;
    }
    while (i > 0 && (s[i - 1] == ' ' || s[i - 1] == '\t' || s[i - 1] == '*')) {
        has_space_before_name = 1;
        i--;
    }
    if (!has_space_before_name || i == 0) {
        return 0;
    }
    /* Reject assignment expressions like `x = foo(a);` */
    if (memchr(s, '=', (size_t)before_paren) != NULL) {
        return 0;
    }
    if (out_sig_end != NULL) {
        *out_sig_end = end - 1; /* index of ';' */
    }
    return 1;
}

static int find_empty_brace_on_line(const DitLineView *line, int32_t *out_pos) {
    int32_t i;
    for (i = 0; i < line->len; ++i) {
        if (line->ptr[i] == '{') {
            int32_t j = i + 1;
            while (j < line->len &&
                   (line->ptr[j] == ' ' || line->ptr[j] == '\t')) {
                j++;
            }
            if (j < line->len && line->ptr[j] == '}') {
                if (out_pos != NULL) {
                    *out_pos = i;
                }
                return 1;
            }
        }
    }
    return 0;
}

static int is_blank_line(const DitLineView *line) {
    int32_t i;
    for (i = 0; i < line->len; ++i) {
        if (line->ptr[i] != ' ' && line->ptr[i] != '\t') {
            return 0;
        }
    }
    return 1;
}

/* ============================================================================
 * 1. Multi-line Next Edit Prediction
 * ============================================================================ */

int32_t dit_ai_predict_next_edit(const char *src,
                                 int32_t cursor_line,
                                 int32_t *out_target_line,
                                 char *out_suggestion,
                                 int32_t out_cap) {
    DitLineView *lines = NULL;
    int32_t count = 0;
    int32_t i;
    int32_t brace_depth = 0;
    int32_t last_open_line = -1;
    int32_t last_open_indent = 0;
    DitBufWriter bw;

    if (src == NULL || out_target_line == NULL || out_suggestion == NULL ||
        out_cap <= 0 || cursor_line < 1) {
        return -1;
    }

    out_suggestion[0] = '\0';
    *out_target_line = 0;

    if (split_lines(src, &lines, &count) != 0) {
        return -1;
    }
    if (count == 0 || cursor_line > count) {
        free(lines);
        return 0;
    }

    /* Track brace balance across the whole file */
    for (i = 0; i < count; ++i) {
        int32_t j;
        for (j = 0; j < lines[i].len; ++j) {
            if (lines[i].ptr[j] == '{') {
                brace_depth++;
                last_open_line = i;
                last_open_indent = leading_indent_len(&lines[i]);
            } else if (lines[i].ptr[j] == '}') {
                if (brace_depth > 0) {
                    brace_depth--;
                }
            }
        }
    }

    bw_init(&bw, out_suggestion, out_cap);

    for (i = cursor_line - 1; i < count; ++i) {
        const DitLineView *ln = &lines[i];
        int32_t indent = leading_indent_len(ln);
        int32_t end = trimmed_end_len(ln);
        const char *hit;
        int32_t brace_pos = 0;
        int32_t sig_end = 0;

        /* 1. TODO / FIXME markers */
        hit = find_ci_substr(ln->ptr, ln->len, "TODO");
        if (hit == NULL) {
            hit = find_ci_substr(ln->ptr, ln->len, "FIXME");
        }
        if (hit != NULL) {
            const char *msg = hit;
            int32_t rem;
            while (msg < ln->ptr + end && is_ident_char(*msg)) {
                msg++;
            }
            while (msg < ln->ptr + end &&
                   (*msg == ':' || *msg == '-' || *msg == ' ' || *msg == '\t')) {
                msg++;
            }
            rem = (int32_t)((ln->ptr + end) - msg);

            bw_append_mem(&bw, ln->ptr, indent);
            if (rem > 0) {
                bw_append_str(&bw, "/* implemented: ");
                bw_append_mem(&bw, msg, rem);
                bw_append_str(&bw, " */\n");
            } else {
                bw_append_str(&bw, "/* implemented */\n");
            }
            bw_append_mem(&bw, ln->ptr, indent);
            bw_append_str(&bw, "return 0;");

            if (bw.overflow) {
                free(lines);
                return -1;
            }
            *out_target_line = i + 1;
            free(lines);
            return 1;
        }

        /* 2. Empty `{}` stub on a single line */
        if (find_empty_brace_on_line(ln, &brace_pos)) {
            bw_append_mem(&bw, ln->ptr, brace_pos + 1);
            bw_append_char(&bw, '\n');
            bw_append_mem(&bw, ln->ptr, indent);
            bw_append_str(&bw, "    /* implement body */\n");
            bw_append_mem(&bw, ln->ptr, indent);
            bw_append_str(&bw, "    return 0;\n");
            bw_append_mem(&bw, ln->ptr, indent);
            bw_append_char(&bw, '}');

            if (bw.overflow) {
                free(lines);
                return -1;
            }
            *out_target_line = i + 1;
            free(lines);
            return 1;
        }

        /* 3. Empty multi-line `{` followed by `}` */
        if (end > indent && ln->ptr[end - 1] == '{') {
            int32_t k = i + 1;
            while (k < count && is_blank_line(&lines[k])) {
                k++;
            }
            if (k < count) {
                int32_t kindent = leading_indent_len(&lines[k]);
                if (kindent < lines[k].len && lines[k].ptr[kindent] == '}') {
                    bw_append_mem(&bw, ln->ptr, indent);
                    bw_append_str(&bw, "    /* implement body */\n");
                    bw_append_mem(&bw, ln->ptr, indent);
                    bw_append_str(&bw, "    return 0;");

                    if (bw.overflow) {
                        free(lines);
                        return -1;
                    }
                    *out_target_line = i + 1;
                    free(lines);
                    return 1;
                }
            }
        }

        /* 4. Matching function declaration prototype */
        if (is_func_declaration(ln, &sig_end)) {
            bw_append_mem(&bw, ln->ptr, sig_end);
            bw_append_str(&bw, " {\n");
            bw_append_mem(&bw, ln->ptr, indent);
            bw_append_str(&bw, "    return 0;\n");
            bw_append_mem(&bw, ln->ptr, indent);
            bw_append_char(&bw, '}');

            if (bw.overflow) {
                free(lines);
                return -1;
            }
            *out_target_line = i + 1;
            free(lines);
            return 1;
        }
    }

    /* 5. Unclosed brace anywhere with missing closing '}' */
    if (brace_depth > 0 && last_open_line >= 0) {
        const DitLineView *open_ln = &lines[last_open_line];
        int32_t target = (last_open_line >= cursor_line - 1)
                             ? (last_open_line + 1)
                             : count;
        bw_append_mem(&bw, open_ln->ptr, last_open_indent);
        bw_append_str(&bw, "    return 0;\n");
        bw_append_mem(&bw, open_ln->ptr, last_open_indent);
        bw_append_char(&bw, '}');

        if (bw.overflow) {
            free(lines);
            return -1;
        }
        *out_target_line = target;
        free(lines);
        return 1;
    }

    free(lines);
    return 0;
}

/* ============================================================================
 * 2. Inline Edit (Ctrl+K) Diff Preview & Accept/Reject
 * ============================================================================ */

static void emit_diff_line(DitBufWriter *bw,
                           const char *prefix,
                           const DitLineView *line) {
    bw_append_str(bw, prefix);
    bw_append_mem(bw, line->ptr, line->len);
    bw_append_char(bw, '\n');
}

#define DIT_LCS_LIMIT 64

int32_t dit_ai_inline_diff(const char *before,
                           const char *after,
                           char *out_diff,
                           int32_t out_cap) {
    DitLineView *a = NULL;
    DitLineView *b = NULL;
    int32_t na = 0, nb = 0;
    int32_t prefix = 0;
    int32_t suffix = 0;
    int32_t mid_a, mid_b;
    int32_t i, j;
    DitBufWriter bw;

    if (before == NULL || after == NULL || out_diff == NULL || out_cap <= 0) {
        return -1;
    }

    if (split_lines(before, &a, &na) != 0) {
        return -1;
    }
    if (split_lines(after, &b, &nb) != 0) {
        free(a);
        return -1;
    }

    bw_init(&bw, out_diff, out_cap);

    while (prefix < na && prefix < nb && line_eq(&a[prefix], &b[prefix])) {
        prefix++;
    }
    while (suffix < (na - prefix) && suffix < (nb - prefix) &&
           line_eq(&a[na - 1 - suffix], &b[nb - 1 - suffix])) {
        suffix++;
    }

    for (i = 0; i < prefix; ++i) {
        emit_diff_line(&bw, "  ", &a[i]);
    }

    mid_a = na - prefix - suffix;
    mid_b = nb - prefix - suffix;

    if (mid_a > 0 && mid_b > 0 && mid_a <= DIT_LCS_LIMIT &&
        mid_b <= DIT_LCS_LIMIT) {
        uint16_t dp[DIT_LCS_LIMIT + 1][DIT_LCS_LIMIT + 1];
        for (i = mid_a; i >= 0; --i) {
            for (j = mid_b; j >= 0; --j) {
                if (i == mid_a || j == mid_b) {
                    dp[i][j] = 0;
                } else if (line_eq(&a[prefix + i], &b[prefix + j])) {
                    dp[i][j] = (uint16_t)(dp[i + 1][j + 1] + 1);
                } else {
                    dp[i][j] = (dp[i + 1][j] >= dp[i][j + 1])
                                   ? dp[i + 1][j]
                                   : dp[i][j + 1];
                }
            }
        }
        i = 0;
        j = 0;
        while (i < mid_a && j < mid_b) {
            if (line_eq(&a[prefix + i], &b[prefix + j])) {
                emit_diff_line(&bw, "  ", &a[prefix + i]);
                i++;
                j++;
            } else if (dp[i + 1][j] >= dp[i][j + 1]) {
                emit_diff_line(&bw, "- ", &a[prefix + i]);
                i++;
            } else {
                emit_diff_line(&bw, "+ ", &b[prefix + j]);
                j++;
            }
        }
        while (i < mid_a) {
            emit_diff_line(&bw, "- ", &a[prefix + i]);
            i++;
        }
        while (j < mid_b) {
            emit_diff_line(&bw, "+ ", &b[prefix + j]);
            j++;
        }
    } else {
        for (i = 0; i < mid_a; ++i) {
            emit_diff_line(&bw, "- ", &a[prefix + i]);
        }
        for (j = 0; j < mid_b; ++j) {
            emit_diff_line(&bw, "+ ", &b[prefix + j]);
        }
    }

    for (i = na - suffix; i < na; ++i) {
        emit_diff_line(&bw, "  ", &a[i]);
    }

    free(a);
    free(b);

    if (bw.overflow) {
        return -1;
    }
    return bw.len;
}

int32_t dit_ai_apply_hunk(const char *before,
                          const char *after,
                          int32_t accept,
                          char *out,
                          int32_t out_cap) {
    const char *src;
    size_t len;

    if (before == NULL || after == NULL || out == NULL || out_cap <= 0) {
        return -1;
    }

    src = (accept != 0) ? after : before;
    len = strlen(src);
    if (len >= (size_t)out_cap) {
        return -1;
    }
    if (len > 0) {
        memcpy(out, src, len);
    }
    out[len] = '\0';
    return (int32_t)len;
}

/* ============================================================================
 * 3. Checkpoints / Instant Rollback
 * ============================================================================ */

void dit_ckpt_init(DitCheckpointRing *ring) {
    if (ring == NULL) {
        return;
    }
    memset(ring, 0, sizeof(*ring));
}

int32_t dit_ckpt_save(DitCheckpointRing *ring,
                      const char *label,
                      const char *text) {
    int32_t slot;
    size_t lbl_len;
    size_t txt_len;

    if (ring == NULL || text == NULL) {
        return -1;
    }
    if (ring->count < 0 || ring->count > DIT_CKPT_MAX) {
        return -1;
    }

    if (ring->count == DIT_CKPT_MAX) {
        memmove(&ring->items[0],
                &ring->items[1],
                (size_t)(DIT_CKPT_MAX - 1) * sizeof(DitCheckpoint));
        slot = DIT_CKPT_MAX - 1;
    } else {
        slot = ring->count;
        ring->count++;
    }

    memset(&ring->items[slot], 0, sizeof(DitCheckpoint));

    if (label != NULL) {
        lbl_len = strlen(label);
        if (lbl_len >= sizeof(ring->items[slot].label)) {
            lbl_len = sizeof(ring->items[slot].label) - 1;
        }
        if (lbl_len > 0) {
            memcpy(ring->items[slot].label, label, lbl_len);
        }
        ring->items[slot].label[lbl_len] = '\0';
    }

    txt_len = strlen(text);
    if (txt_len >= (size_t)DIT_CKPT_BUF) {
        txt_len = (size_t)(DIT_CKPT_BUF - 1);
    }
    if (txt_len > 0) {
        memcpy(ring->items[slot].text, text, txt_len);
    }
    ring->items[slot].text[txt_len] = '\0';
    ring->items[slot].len = (int32_t)txt_len;

    return ring->count;
}

int32_t dit_ckpt_restore(const DitCheckpointRing *ring,
                         int32_t idx,
                         char *out,
                         int32_t out_cap) {
    int32_t len;

    if (ring == NULL || out == NULL || out_cap <= 0) {
        return -1;
    }
    if (idx < 0 || idx >= ring->count || idx >= DIT_CKPT_MAX) {
        return -1;
    }
    len = ring->items[idx].len;
    if (len < 0 || len >= out_cap) {
        return -1;
    }
    if (len > 0) {
        memcpy(out, ring->items[idx].text, (size_t)len);
    }
    out[len] = '\0';
    return len;
}

/* ============================================================================
 * 4. Rules & Context Mentions
 * ============================================================================ */

static int match_mention_token(const char *s, const char *token) {
    int32_t tlen = (int32_t)strlen(token);
    int32_t i;
    for (i = 0; i < tlen; ++i) {
        if (s[i] == '\0' ||
            tolower((unsigned char)s[i]) != tolower((unsigned char)token[i])) {
            return 0;
        }
    }
    if (s[tlen] != '\0' && is_ident_char(s[tlen])) {
        return 0;
    }
    return 1;
}

int32_t dit_ai_parse_mentions(const char *prompt) {
    int32_t mask = 0;
    const char *p = prompt;

    if (prompt == NULL) {
        return 0;
    }

    while (*p != '\0') {
        if (*p == '@') {
            int valid_prefix = (p == prompt) ||
                               (!is_ident_char(p[-1]) && p[-1] != '.');
            if (valid_prefix) {
                const char *tok = p + 1;
                if (match_mention_token(tok, "file")) {
                    mask |= DIT_MENTION_FILE;
                } else if (match_mention_token(tok, "docs")) {
                    mask |= DIT_MENTION_DOCS;
                } else if (match_mention_token(tok, "git")) {
                    mask |= DIT_MENTION_GIT;
                } else if (match_mention_token(tok, "web")) {
                    mask |= DIT_MENTION_WEB;
                } else if (match_mention_token(tok, "codebase")) {
                    mask |= DIT_MENTION_CODEBASE;
                }
            }
        }
        p++;
    }

    return mask;
}

static int join_path(const char *dir,
                     const char *rel,
                     char *out_path,
                     size_t cap) {
    size_t dlen = strlen(dir);
    size_t rlen = strlen(rel);
    while (dlen > 0 && (dir[dlen - 1] == '/' || dir[dlen - 1] == '\\')) {
        dlen--;
    }
    if (dlen + 1 + rlen + 1 > cap) {
        return -1;
    }
    if (dlen > 0) {
        memcpy(out_path, dir, dlen);
    }
    out_path[dlen] = '/';
    memcpy(out_path + dlen + 1, rel, rlen);
    out_path[dlen + 1 + rlen] = '\0';
    return 0;
}

int32_t dit_ai_load_rules(const char *workspace_dir,
                          char *out_rules,
                          int32_t out_cap) {
    char path[1024];
    FILE *fp = NULL;
    size_t n;

    if (workspace_dir == NULL || workspace_dir[0] == '\0' ||
        out_rules == NULL || out_cap <= 0) {
        return -1;
    }

    out_rules[0] = '\0';

    if (join_path(workspace_dir, ".diteditor/rules.md", path, sizeof(path)) !=
        0) {
        return -1;
    }
    fp = fopen(path, "rb");
    if (fp == NULL) {
        if (join_path(workspace_dir, ".cursor/rules", path, sizeof(path)) !=
            0) {
            return -1;
        }
        fp = fopen(path, "rb");
    }
    if (fp == NULL) {
        return 0;
    }

    n = fread(out_rules, 1, (size_t)(out_cap - 1), fp);
    if (ferror(fp)) {
        fclose(fp);
        out_rules[0] = '\0';
        return -1;
    }
    out_rules[n] = '\0';
    fclose(fp);
    return (int32_t)n;
}

/* ============================================================================
 * 5. Terminal Auto-Fix Prompt Builder
 * ============================================================================ */

static int line_has_error_marker(const char *line, int32_t len) {
    return find_ci_substr(line, len, "error") != NULL ||
           find_ci_substr(line, len, "fail") != NULL ||
           find_ci_substr(line, len, "undefined") != NULL ||
           find_ci_substr(line, len, "fatal") != NULL;
}

int32_t dit_ai_terminal_autofix_prompt(const char *term_output,
                                       char *out_prompt,
                                       int32_t out_cap) {
    static const char k_header[] = "Fix the following build/test errors:\n";
    DitBufWriter bw;
    const char *p = term_output;
    int found = 0;

    if (term_output == NULL || out_prompt == NULL || out_cap <= 0) {
        return -1;
    }

    bw_init(&bw, out_prompt, out_cap);

    while (*p != '\0') {
        const char *start = p;
        const char *nl = strchr(p, '\n');
        int32_t len;
        if (nl != NULL) {
            len = (int32_t)(nl - start);
            p = nl + 1;
        } else {
            len = (int32_t)strlen(start);
            p = start + len;
        }
        if (len > 0 && start[len - 1] == '\r') {
            len--;
        }

        if (line_has_error_marker(start, len)) {
            if (!found) {
                if (bw_append_str(&bw, k_header) != 0) {
                    return -1;
                }
                found = 1;
            }
            if (len + 1 > bw.cap - 1 - bw.len) {
                /* Stop cleanly before overflowing the prompt buffer. */
                break;
            }
            bw_append_mem(&bw, start, len);
            bw_append_char(&bw, '\n');
        }
    }

    if (!found) {
        out_prompt[0] = '\0';
        return 0;
    }
    return bw.len;
}
