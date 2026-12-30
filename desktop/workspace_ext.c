#include "workspace_ext.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct DitI18nEntry {
    const char *key;
    const char *labels[3]; /* 0 = en, 1 = id, 2 = ja */
} DitI18nEntry;

static const DitI18nEntry DIT_I18N_TABLE[] = {
    { "explorer",   { "Explorer",   "Penjelajah", "\xe3\x82\xa8\xe3\x82\xaf\xe3\x82\xb9\xe3\x83\x97\xe3\x83\xad\xe3\x83\xbc\xe3\x83\xa9\xe3\x83\xbc" } },
    { "terminal",   { "Terminal",   "Terminal",   "\xe3\x82\xbf\xe3\x83\xbc\xe3\x83\x9f\xe3\x83\x8a\xe3\x83\xab" } },
    { "debug",      { "Debug",      "Debug",      "\xe3\x83\x87\xe3\x83\x90\xe3\x83\x83\xe3\x82\xb0" } },
    { "tasks",      { "Tasks",      "Tugas",      "\xe3\x82\xbf\xe3\x82\xb9\xe3\x82\xaf" } },
    { "merge",      { "Merge",      "Gabung",     "\xe3\x83\x9e\xe3\x83\xbc\xe3\x82\xb8" } },
    { "ai",         { "AI",         "AI",         "AI" } },
    { "problems",   { "Problems",   "Masalah",    "\xe5\x95\x8f\xe9\xa1\x8c" } },
    { "save",       { "Save",       "Simpan",     "\xe4\xbf\x9d\xe5\xad\x98" } },
    { "ready",      { "Ready",      "Siap",       "\xe6\xba\x96\xe5\x82\x99\xe5\xae\x8c\xe4\xba\x86" } },
    { "trusted",    { "Trusted",    "Dipercaya",  "\xe4\xbf\xa1\xe9\xa0\xbc\xe6\xb8\x88\xe3\x81\xbf" } },
    { "restricted", { "Restricted", "Terbatas",   "\xe5\x88\xb6\xe9\x99\x90\xe4\xbb\x98\xe3\x81\x8d" } },
};

static const size_t DIT_I18N_COUNT = sizeof(DIT_I18N_TABLE) / sizeof(DIT_I18N_TABLE[0]);

const char *dit_i18n_label(int32_t locale, const char *key) {
    int32_t loc;
    size_t i;

    if (key == NULL) {
        return "";
    }

    loc = (locale >= 0 && locale <= 2) ? locale : 0;

    for (i = 0; i < DIT_I18N_COUNT; ++i) {
        if (strcmp(DIT_I18N_TABLE[i].key, key) == 0) {
            return DIT_I18N_TABLE[i].labels[loc];
        }
    }

    return key;
}

int dit_a11y_announce(char *out, int out_cap, int32_t locale, const char *role, const char *value) {
    const char *role_label;
    int has_role;
    int has_value;
    int n;

    if (out == NULL || out_cap <= 0) {
        return -1;
    }

    out[0] = '\0';

    has_role = (role != NULL && role[0] != '\0');
    has_value = (value != NULL && value[0] != '\0');

    if (has_role) {
        role_label = dit_i18n_label(locale, role);
    } else {
        role_label = "";
    }

    if (has_role && has_value) {
        n = snprintf(out, (size_t)out_cap, "%s: %s", role_label, value);
    } else if (has_role) {
        n = snprintf(out, (size_t)out_cap, "%s", role_label);
    } else if (has_value) {
        n = snprintf(out, (size_t)out_cap, "%s", value);
    } else {
        return 0;
    }

    if (n < 0) {
        out[0] = '\0';
        return -1;
    }

    if (n >= out_cap) {
        out[out_cap - 1] = '\0';
        return out_cap - 1;
    }

    return n;
}

static const char *skip_ws(const char *p) {
    while (*p != '\0' && isspace((unsigned char)*p)) {
        ++p;
    }
    return p;
}

/*
 * Scans a JSON string starting at *pp (which must point to opening '"').
 * Advances *pp past the closing '"'.
 * Sets *start to the first byte inside the string and *len to raw byte length.
 * Returns 1 on success, 0 if unterminated.
 */
static int scan_json_string(const char **pp, const char **start, size_t *len) {
    const char *p = *pp;
    const char *s;

    if (*p != '"') {
        return 0;
    }
    ++p;
    s = p;

    while (*p != '\0') {
        if (*p == '\\') {
            ++p;
            if (*p == '\0') {
                return 0;
            }
            ++p;
            continue;
        }
        if (*p == '"') {
            if (start != NULL) {
                *start = s;
            }
            if (len != NULL) {
                *len = (size_t)(p - s);
            }
            *pp = p + 1;
            return 1;
        }
        ++p;
    }

    return 0;
}

static int json_str_eq(const char *s, size_t len, const char *lit) {
    size_t lit_len = strlen(lit);
    return len == lit_len && memcmp(s, lit, lit_len) == 0;
}

static int is_non_empty_json_string(const char *s, size_t len) {
    size_t i;
    for (i = 0; i < len; ++i) {
        if (!isspace((unsigned char)s[i])) {
            return 1;
        }
    }
    return 0;
}

int dit_ext_validate_manifest(const char *json) {
    const char *p;
    int depth = 0;
    int has_name = 0;
    int has_version = 0;
    int has_main = 0;

    if (json == NULL) {
        return 0;
    }

    p = skip_ws(json);
    if (*p != '{') {
        return 0;
    }

    while (*p != '\0') {
        if (*p == '{' || *p == '[') {
            ++depth;
            ++p;
            continue;
        }
        if (*p == '}' || *p == ']') {
            --depth;
            ++p;
            if (depth == 0) {
                break;
            }
            if (depth < 0) {
                return 0;
            }
            continue;
        }
        if (*p == '"') {
            const char *key_start = NULL;
            size_t key_len = 0;
            const char *after_key;

            if (!scan_json_string(&p, &key_start, &key_len)) {
                return 0;
            }

            if (depth == 1) {
                after_key = skip_ws(p);
                if (*after_key == ':') {
                    int *flag = NULL;
                    if (json_str_eq(key_start, key_len, "name")) {
                        flag = &has_name;
                    } else if (json_str_eq(key_start, key_len, "version")) {
                        flag = &has_version;
                    } else if (json_str_eq(key_start, key_len, "main")) {
                        flag = &has_main;
                    }

                    if (flag != NULL) {
                        const char *val_p = skip_ws(after_key + 1);
                        const char *val_start = NULL;
                        size_t val_len = 0;

                        if (*val_p != '"' || !scan_json_string(&val_p, &val_start, &val_len)) {
                            return 0;
                        }
                        if (!is_non_empty_json_string(val_start, val_len)) {
                            return 0;
                        }
                        *flag = 1;
                        p = val_p;
                    }
                }
            }
            continue;
        }
        ++p;
    }

    if (depth != 0) {
        return 0;
    }

    return (has_name && has_version && has_main) ? 1 : 0;
}

int dit_ws_count_folders(const char *code_workspace_json) {
    const char *p;
    int count = 0;

    if (code_workspace_json == NULL) {
        return 0;
    }

    p = code_workspace_json;
    while (*p != '\0') {
        if (*p == '"') {
            const char *str_start = NULL;
            size_t str_len = 0;
            const char *after;

            if (!scan_json_string(&p, &str_start, &str_len)) {
                break;
            }
            if (json_str_eq(str_start, str_len, "path")) {
                after = skip_ws(p);
                if (*after == ':') {
                    ++count;
                }
            }
            continue;
        }
        ++p;
    }

    return count;
}

int dit_session_save_state(const char *path,
                           int32_t active_tab,
                           int32_t cursor_line,
                           int32_t cursor_col,
                           int32_t scroll_y) {
    FILE *fp;
    int written;

    if (path == NULL || path[0] == '\0') {
        return -1;
    }

    fp = fopen(path, "wb");
    if (fp == NULL) {
        return -1;
    }

    written = fprintf(fp,
                      "{\"activeTab\":%" PRId32 ",\"line\":%" PRId32 ",\"col\":%" PRId32 ",\"scrollY\":%" PRId32 "}\n",
                      active_tab,
                      cursor_line,
                      cursor_col,
                      scroll_y);
    if (written < 0) {
        (void)fclose(fp);
        return -1;
    }

    if (fclose(fp) != 0) {
        return -1;
    }

    return 0;
}

static int parse_json_int32(const char *p, const char **end_out, int32_t *val_out) {
    char *endptr = NULL;
    long v;

    p = skip_ws(p);
    if (*p != '-' && !isdigit((unsigned char)*p)) {
        return 0;
    }

    errno = 0;
    v = strtol(p, &endptr, 10);
    if (errno == ERANGE || endptr == p || v < (long)INT32_MIN || v > (long)INT32_MAX) {
        return 0;
    }

    *val_out = (int32_t)v;
    if (end_out != NULL) {
        *end_out = endptr;
    }
    return 1;
}

int dit_session_load_state(const char *path,
                           int32_t *active_tab,
                           int32_t *cursor_line,
                           int32_t *cursor_col,
                           int32_t *scroll_y) {
    FILE *fp;
    char buf[1024];
    size_t nread;
    const char *p;
    int depth = 0;
    int got_tab = 0;
    int got_line = 0;
    int got_col = 0;
    int got_scroll = 0;
    int32_t v_tab = 0;
    int32_t v_line = 0;
    int32_t v_col = 0;
    int32_t v_scroll = 0;

    if (path == NULL || path[0] == '\0') {
        return -1;
    }

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return -1;
    }

    nread = fread(buf, 1, sizeof(buf) - 1, fp);
    if (ferror(fp)) {
        (void)fclose(fp);
        return -1;
    }
    (void)fclose(fp);
    buf[nread] = '\0';

    p = skip_ws(buf);
    if (*p != '{') {
        return -1;
    }

    while (*p != '\0') {
        if (*p == '{' || *p == '[') {
            ++depth;
            ++p;
            continue;
        }
        if (*p == '}' || *p == ']') {
            --depth;
            ++p;
            if (depth == 0) {
                break;
            }
            if (depth < 0) {
                return -1;
            }
            continue;
        }
        if (*p == '"') {
            const char *key_start = NULL;
            size_t key_len = 0;
            const char *after_key;

            if (!scan_json_string(&p, &key_start, &key_len)) {
                return -1;
            }

            if (depth == 1) {
                after_key = skip_ws(p);
                if (*after_key == ':') {
                    int32_t *target = NULL;
                    int *got = NULL;

                    if (json_str_eq(key_start, key_len, "activeTab")) {
                        target = &v_tab;
                        got = &got_tab;
                    } else if (json_str_eq(key_start, key_len, "line")) {
                        target = &v_line;
                        got = &got_line;
                    } else if (json_str_eq(key_start, key_len, "col")) {
                        target = &v_col;
                        got = &got_col;
                    } else if (json_str_eq(key_start, key_len, "scrollY")) {
                        target = &v_scroll;
                        got = &got_scroll;
                    }

                    if (target != NULL) {
                        const char *next = NULL;
                        if (!parse_json_int32(after_key + 1, &next, target)) {
                            return -1;
                        }
                        *got = 1;
                        p = next;
                    }
                }
            }
            continue;
        }
        ++p;
    }

    if (depth != 0 || !got_tab || !got_line || !got_col || !got_scroll) {
        return -1;
    }

    if (active_tab != NULL) {
        *active_tab = v_tab;
    }
    if (cursor_line != NULL) {
        *cursor_line = v_line;
    }
    if (cursor_col != NULL) {
        *cursor_col = v_col;
    }
    if (scroll_y != NULL) {
        *scroll_y = v_scroll;
    }

    return 0;
}
