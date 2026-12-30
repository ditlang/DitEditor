#include "dit_tools.h"

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ============================================================================
 * Internal C99 helpers
 * ============================================================================ */

static int jb_ci_char_eq(unsigned char a, unsigned char b) {
    return tolower(a) == tolower(b);
}

static int jb_ci_eq(const char *a, const char *b) {
    while (*a && *b) {
        if (!jb_ci_char_eq((unsigned char)*a, (unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

static int jb_ci_starts_with_word(const char *s, const char *kw) {
    size_t i = 0;
    while (kw[i] != '\0') {
        if (s[i] == '\0' || !jb_ci_char_eq((unsigned char)s[i], (unsigned char)kw[i])) {
            return 0;
        }
        i++;
    }
    if (s[i] == '\0') {
        return 1;
    }
    return isspace((unsigned char)s[i]) || s[i] == '(' || s[i] == ';' || s[i] == ',';
}

static const char *jb_skip_ws(const char *p) {
    while (p && *p && isspace((unsigned char)*p)) {
        p++;
    }
    return p;
}

static const char *jb_skip_hws(const char *p) {
    while (p && (*p == ' ' || *p == '\t')) {
        p++;
    }
    return p;
}

typedef struct {
    char *buf;
    int32_t cap;
    int32_t len;
    int overflow;
} JbBuf;

static void jb_buf_init(JbBuf *b, char *out, int32_t out_cap) {
    b->buf = out;
    b->cap = out_cap;
    b->len = 0;
    b->overflow = 0;
    if (out && out_cap > 0) {
        out[0] = '\0';
    }
}

static void jb_buf_putc(JbBuf *b, char c) {
    if (b->overflow) {
        return;
    }
    if (b->len + 1 >= b->cap) {
        b->overflow = 1;
        return;
    }
    b->buf[b->len++] = c;
    b->buf[b->len] = '\0';
}

static void jb_buf_puts(JbBuf *b, const char *s) {
    if (!s) {
        return;
    }
    while (*s) {
        jb_buf_putc(b, *s++);
    }
}

static void jb_buf_putn(JbBuf *b, const char *s, size_t n) {
    size_t i;
    if (!s) {
        return;
    }
    for (i = 0; i < n; i++) {
        jb_buf_putc(b, s[i]);
    }
}

/* ============================================================================
 * 1. Built-in Database & SQL Client
 * ============================================================================ */

#define JB_MAX_COLS 128
#define JB_MAX_COL_NAME 64

typedef struct {
    char names[JB_MAX_COLS][JB_MAX_COL_NAME];
    int32_t count;
} JbColList;

static int jb_col_list_contains(const JbColList *list, const char *name) {
    int32_t i;
    for (i = 0; i < list->count; i++) {
        if (jb_ci_eq(list->names[i], name)) {
            return 1;
        }
    }
    return 0;
}

static void jb_col_list_add(JbColList *list, const char *name) {
    size_t len;
    if (!name || name[0] == '\0' || list->count >= JB_MAX_COLS) {
        return;
    }
    if (jb_col_list_contains(list, name)) {
        return;
    }
    len = strlen(name);
    if (len >= JB_MAX_COL_NAME) {
        len = JB_MAX_COL_NAME - 1;
    }
    memcpy(list->names[list->count], name, len);
    list->names[list->count][len] = '\0';
    list->count++;
}

static int jb_is_sql_constraint(const char *trimmed) {
    if (jb_ci_starts_with_word(trimmed, "PRIMARY")) {
        const char *after = jb_skip_ws(trimmed + 7);
        if (jb_ci_starts_with_word(after, "KEY")) {
            return 1;
        }
    }
    if (jb_ci_starts_with_word(trimmed, "FOREIGN")) {
        const char *after = jb_skip_ws(trimmed + 7);
        if (jb_ci_starts_with_word(after, "KEY")) {
            return 1;
        }
    }
    if (jb_ci_starts_with_word(trimmed, "CONSTRAINT") ||
        jb_ci_starts_with_word(trimmed, "UNIQUE") ||
        jb_ci_starts_with_word(trimmed, "CHECK") ||
        jb_ci_starts_with_word(trimmed, "INDEX")) {
        return 1;
    }
    if (jb_ci_starts_with_word(trimmed, "KEY")) {
        const char *after = jb_skip_ws(trimmed + 3);
        if (*after == '(' || isalpha((unsigned char)*after) || *after == '`' || *after == '"') {
            /* Heuristic: table-level KEY <name> (...) or KEY (...) */
            if (strchr(after, '(') != NULL) {
                return 1;
            }
        }
    }
    return 0;
}

static void jb_extract_col_token(const char *start, const char *end, JbColList *out) {
    char trimmed[JB_MAX_COL_NAME * 2];
    char name[JB_MAX_COL_NAME];
    size_t len = 0;
    size_t ni = 0;
    const char *p = start;
    const char *q = end;

    while (p < q && isspace((unsigned char)*p)) {
        p++;
    }
    while (q > p && (isspace((unsigned char)q[-1]) || q[-1] == ';')) {
        q--;
    }
    if (p >= q) {
        return;
    }

    /* Skip SQL single-line comments */
    if ((q - p) >= 2 && p[0] == '-' && p[1] == '-') {
        return;
    }

    len = (size_t)(q - p);
    if (len >= sizeof(trimmed)) {
        len = sizeof(trimmed) - 1;
    }
    memcpy(trimmed, p, len);
    trimmed[len] = '\0';

    if (jb_is_sql_constraint(trimmed)) {
        return;
    }

    p = trimmed;
    if (*p == '`' || *p == '"' || *p == '[') {
        char close_ch = (*p == '[') ? ']' : *p;
        p++;
        while (*p && *p != close_ch && ni + 1 < sizeof(name)) {
            name[ni++] = *p++;
        }
    } else {
        while (*p && !isspace((unsigned char)*p) && *p != ',' && *p != ';' &&
               *p != '(' && *p != ')' && ni + 1 < sizeof(name)) {
            name[ni++] = *p++;
        }
    }
    name[ni] = '\0';

    if (ni > 0) {
        jb_col_list_add(out, name);
    }
}

static void jb_parse_schema_cols(const char *schema, JbColList *out) {
    const char *p;
    const char *body_start;
    const char *body_end;
    const char *tok_start;
    int paren_depth = 0;

    out->count = 0;
    if (!schema) {
        return;
    }

    p = jb_skip_ws(schema);
    body_start = p;
    body_end = p + strlen(p);

    /* If input looks like a CREATE TABLE statement, extract its (...) body. */
    if (jb_ci_starts_with_word(p, "CREATE")) {
        const char *open_p = strchr(p, '(');
        if (open_p) {
            int depth = 1;
            const char *cur = open_p + 1;
            const char *close_p = NULL;
            while (*cur && depth > 0) {
                if (*cur == '(') {
                    depth++;
                } else if (*cur == ')') {
                    depth--;
                    if (depth == 0) {
                        close_p = cur;
                        break;
                    }
                }
                cur++;
            }
            if (close_p) {
                body_start = open_p + 1;
                body_end = close_p;
            }
        }
    }

    tok_start = body_start;
    for (p = body_start; p < body_end; p++) {
        if (*p == '(') {
            paren_depth++;
        } else if (*p == ')' && paren_depth > 0) {
            paren_depth--;
        } else if (paren_depth == 0 && (*p == ',' || *p == '\n' || *p == '\r')) {
            jb_extract_col_token(tok_start, p, out);
            tok_start = p + 1;
        }
    }
    if (tok_start < body_end) {
        jb_extract_col_token(tok_start, body_end, out);
    }
}

int32_t dit_sql_schema_diff(const char *schema_a,
                               const char *schema_b,
                               char *out,
                               int32_t out_cap) {
    JbColList a;
    JbColList b;
    JbBuf buf;
    int32_t i;

    if (!schema_a || !schema_b || !out || out_cap <= 0) {
        return -1;
    }

    jb_parse_schema_cols(schema_a, &a);
    jb_parse_schema_cols(schema_b, &b);
    jb_buf_init(&buf, out, out_cap);

    for (i = 0; i < a.count; i++) {
        if (!jb_col_list_contains(&b, a.names[i])) {
            jb_buf_puts(&buf, "- ");
            jb_buf_puts(&buf, a.names[i]);
            jb_buf_putc(&buf, '\n');
        }
    }
    for (i = 0; i < b.count; i++) {
        if (!jb_col_list_contains(&a, b.names[i])) {
            jb_buf_puts(&buf, "+ ");
            jb_buf_puts(&buf, b.names[i]);
            jb_buf_putc(&buf, '\n');
        }
    }

    if (buf.overflow) {
        return -1;
    }
    return buf.len;
}

static const char *jb_skip_sql_ws_and_comments(const char *p) {
    while (p && *p) {
        p = jb_skip_ws(p);
        if (p[0] == '-' && p[1] == '-') {
            while (*p && *p != '\n') {
                p++;
            }
            continue;
        }
        break;
    }
    return p;
}

int32_t dit_sql_exec_preview(const char *query, char *out, int32_t out_cap) {
    const char *p;
    JbBuf buf;

    if (!query || !out || out_cap <= 0) {
        return -1;
    }

    p = jb_skip_sql_ws_and_comments(query);
    if (!p || *p == '\0') {
        return -1;
    }

    jb_buf_init(&buf, out, out_cap);

    if (jb_ci_starts_with_word(p, "SHOW")) {
        const char *after = jb_skip_ws(p + 4);
        if (jb_ci_starts_with_word(after, "TABLES")) {
            jb_buf_puts(&buf,
                        "+------------+\n"
                        "| table_name |\n"
                        "+------------+\n"
                        "| users      |\n"
                        "| projects   |\n"
                        "| sessions   |\n"
                        "+------------+\n"
                        "(3 rows)\n");
            return buf.overflow ? -1 : buf.len;
        }
    }

    if (jb_ci_starts_with_word(p, "SELECT")) {
        jb_buf_puts(&buf,
                    "+----+----------+\n"
                    "| id | status   |\n"
                    "+----+----------+\n"
                    "| 1  | preview  |\n"
                    "+----+----------+\n"
                    "(1 row preview)\n");
        return buf.overflow ? -1 : buf.len;
    }

    if (jb_ci_starts_with_word(p, "INSERT")) {
        jb_buf_puts(&buf, "OK: INSERT preview (1 row affected)\n");
        return buf.overflow ? -1 : buf.len;
    }

    if (jb_ci_starts_with_word(p, "CREATE")) {
        const char *after = jb_skip_ws(p + 6);
        if (jb_ci_starts_with_word(after, "TABLE")) {
            jb_buf_puts(&buf, "OK: CREATE TABLE preview (schema ready)\n");
            return buf.overflow ? -1 : buf.len;
        }
    }

    jb_buf_puts(&buf, "PREVIEW: Unsupported SQL statement\n");
    return buf.overflow ? -1 : buf.len;
}

/* ============================================================================
 * 2. Built-in HTTP / REST Client (.http)
 * ============================================================================ */

static int jb_is_http_method(const char *m) {
    return jb_ci_eq(m, "GET") ||
           jb_ci_eq(m, "POST") ||
           jb_ci_eq(m, "PUT") ||
           jb_ci_eq(m, "DELETE") ||
           jb_ci_eq(m, "PATCH");
}

static int jb_env_lookup(const char *env_kv,
                         const char *key,
                         size_t key_len,
                         const char **out_val,
                         size_t *out_val_len) {
    const char *p;
    if (!env_kv || !key || key_len == 0) {
        return 0;
    }

    p = env_kv;
    while (*p) {
        const char *line_start = p;
        const char *line_end = p;
        const char *eq;
        const char *k_start;
        const char *k_end;
        const char *v_start;
        const char *v_end;

        while (*line_end && *line_end != '\n') {
            line_end++;
        }
        p = (*line_end == '\n') ? (line_end + 1) : line_end;

        line_start = jb_skip_hws(line_start);
        if (line_start >= line_end || *line_start == '\r' || *line_start == '#') {
            continue;
        }

        eq = line_start;
        while (eq < line_end && *eq != '=') {
            eq++;
        }
        if (eq >= line_end) {
            continue;
        }

        k_start = line_start;
        k_end = eq;
        while (k_end > k_start && (k_end[-1] == ' ' || k_end[-1] == '\t')) {
            k_end--;
        }

        v_start = eq + 1;
        v_end = line_end;
        while (v_end > v_start && v_end[-1] == '\r') {
            v_end--;
        }

        if ((size_t)(k_end - k_start) == key_len &&
            memcmp(k_start, key, key_len) == 0) {
            *out_val = v_start;
            *out_val_len = (size_t)(v_end - v_start);
            return 1;
        }
    }
    return 0;
}

static int jb_expand_vars(const char *src,
                          size_t src_len,
                          const char *env_kv,
                          char *dst,
                          size_t dst_cap) {
    JbBuf buf;
    size_t i = 0;

    jb_buf_init(&buf, dst, (int32_t)dst_cap);
    while (i < src_len) {
        if (i + 1 < src_len && src[i] == '{' && src[i + 1] == '{') {
            size_t j = i + 2;
            size_t found = 0;
            while (j + 1 < src_len) {
                if (src[j] == '}' && src[j + 1] == '}') {
                    found = 1;
                    break;
                }
                j++;
            }
            if (found) {
                const char *k_start = src + i + 2;
                const char *k_end = src + j;
                const char *val = NULL;
                size_t val_len = 0;

                while (k_start < k_end && (*k_start == ' ' || *k_start == '\t')) {
                    k_start++;
                }
                while (k_end > k_start && (k_end[-1] == ' ' || k_end[-1] == '\t')) {
                    k_end--;
                }

                if (jb_env_lookup(env_kv, k_start, (size_t)(k_end - k_start), &val, &val_len)) {
                    jb_buf_putn(&buf, val, val_len);
                } else {
                    jb_buf_putn(&buf, src + i, (j + 2) - i);
                }
                i = j + 2;
                continue;
            }
        }
        jb_buf_putc(&buf, src[i++]);
    }

    return buf.overflow ? -1 : 0;
}

int32_t dit_http_parse(const char *http_doc,
                          const char *env_kv,
                          DitHttpReq *out_req) {
    const char *p;
    int got_req = 0;
    int in_body = 0;
    const char *body_start = NULL;
    size_t body_len = 0;
    const char *raw_url_start = NULL;
    size_t raw_url_len = 0;

    if (!http_doc || !out_req) {
        return -1;
    }

    memset(out_req, 0, sizeof(*out_req));
    p = http_doc;

    while (*p) {
        const char *line_start = p;
        const char *line_end = p;
        const char *trimmed;
        const char *t_end;

        while (*line_end && *line_end != '\n') {
            line_end++;
        }
        p = (*line_end == '\n') ? (line_end + 1) : line_end;

        trimmed = line_start;
        while (trimmed < line_end && (*trimmed == ' ' || *trimmed == '\t')) {
            trimmed++;
        }
        t_end = line_end;
        while (t_end > trimmed && (t_end[-1] == '\r' || t_end[-1] == ' ' || t_end[-1] == '\t')) {
            t_end--;
        }

        if (!got_req) {
            const char *m_end;
            const char *u_start;
            const char *u_end;
            size_t m_len;
            size_t i;

            if (trimmed >= t_end) {
                continue;
            }
            if (trimmed[0] == '#' || ((t_end - trimmed) >= 2 && trimmed[0] == '/' && trimmed[1] == '/')) {
                continue;
            }

            m_end = trimmed;
            while (m_end < t_end && !isspace((unsigned char)*m_end)) {
                m_end++;
            }
            m_len = (size_t)(m_end - trimmed);
            if (m_len == 0 || m_len >= sizeof(out_req->method)) {
                return -1;
            }
            for (i = 0; i < m_len; i++) {
                out_req->method[i] = (char)toupper((unsigned char)trimmed[i]);
            }
            out_req->method[m_len] = '\0';

            if (!jb_is_http_method(out_req->method)) {
                return -1;
            }

            u_start = m_end;
            while (u_start < t_end && (*u_start == ' ' || *u_start == '\t')) {
                u_start++;
            }
            if (u_start >= t_end) {
                return -1;
            }
            u_end = u_start;
            while (u_end < t_end && !isspace((unsigned char)*u_end)) {
                u_end++;
            }
            raw_url_start = u_start;
            raw_url_len = (size_t)(u_end - u_start);
            got_req = 1;
            continue;
        }

        if (!in_body) {
            if (trimmed >= t_end) {
                in_body = 1;
                body_start = p;
                break;
            }
            /* Skip headers and comments until the blank line separator. */
            continue;
        }
    }

    if (!got_req || raw_url_len == 0) {
        return -1;
    }

    if (jb_expand_vars(raw_url_start, raw_url_len, env_kv, out_req->url, sizeof(out_req->url)) != 0) {
        return -1;
    }

    if (in_body && body_start && *body_start != '\0') {
        const char *b_end = body_start + strlen(body_start);
        while (b_end > body_start && (b_end[-1] == '\r' || b_end[-1] == '\n')) {
            b_end--;
        }
        body_len = (size_t)(b_end - body_start);
        if (body_len > 0) {
            if (jb_expand_vars(body_start, body_len, env_kv, out_req->body, sizeof(out_req->body)) != 0) {
                return -1;
            }
        }
    }

    return 0;
}

int32_t dit_http_format_curl(const DitHttpReq *req,
                                char *out,
                                int32_t out_cap) {
    JbBuf buf;
    const char *p;

    if (!req || !out || out_cap <= 0) {
        return -1;
    }
    if (req->method[0] == '\0' || req->url[0] == '\0') {
        return -1;
    }

    jb_buf_init(&buf, out, out_cap);
    jb_buf_puts(&buf, "curl -sS -X ");

    for (p = req->method; *p; p++) {
        if (*p == '\r' || *p == '\n') {
            return -1;
        }
        jb_buf_putc(&buf, *p);
    }

    jb_buf_puts(&buf, " \"");
    for (p = req->url; *p; p++) {
        if (*p == '\r' || *p == '\n') {
            return -1;
        }
        if (*p == '\\' || *p == '"' || *p == '$' || *p == '`') {
            jb_buf_putc(&buf, '\\');
        }
        jb_buf_putc(&buf, *p);
    }
    jb_buf_putc(&buf, '"');

    if (req->body[0] != '\0') {
        jb_buf_puts(&buf, " -H \"Content-Type: application/json\" -d '");
        for (p = req->body; *p; p++) {
            if (*p == '\'') {
                jb_buf_puts(&buf, "'\\''");
            } else {
                jb_buf_putc(&buf, *p);
            }
        }
        jb_buf_putc(&buf, '\'');
    }

    if (buf.overflow) {
        return -1;
    }
    return buf.len;
}

/* ============================================================================
 * 3. Test Runner GUI + Code Coverage
 * ============================================================================ */

void dit_cov_record(uint8_t *cov_map,
                       int32_t max_lines,
                       int32_t line,
                       int32_t hit) {
    if (!cov_map || max_lines <= 0 || line < 1 || line > max_lines) {
        return;
    }
    if (hit != 0) {
        cov_map[line - 1] = 2;
    } else if (cov_map[line - 1] == 0) {
        cov_map[line - 1] = 1;
    }
}

int32_t dit_cov_percent(const uint8_t *cov_map, int32_t total_lines) {
    int64_t tracked = 0;
    int64_t covered = 0;
    int32_t i;

    if (!cov_map || total_lines <= 0) {
        return 0;
    }
    for (i = 0; i < total_lines; i++) {
        uint8_t v = cov_map[i];
        if (v == 1 || v == 2) {
            tracked++;
            if (v == 2) {
                covered++;
            }
        }
    }
    if (tracked == 0) {
        return 0;
    }
    return (int32_t)((covered * 100) / tracked);
}

int32_t dit_test_run_summary(const int32_t *results,
                                int32_t count,
                                int32_t rerun_failed_only,
                                DitTestSummary *out) {
    int32_t i;
    int32_t passed = 0;
    int32_t failed = 0;

    if (!out || count < 0 || (count > 0 && !results)) {
        return -1;
    }

    for (i = 0; i < count; i++) {
        if (results[i] != 0) {
            passed++;
        } else {
            failed++;
        }
    }

    out->passed = passed;
    out->failed = failed;
    out->total = rerun_failed_only ? failed : count;
    out->covered_lines = 0;
    out->total_lines = 0;

    return out->failed;
}
