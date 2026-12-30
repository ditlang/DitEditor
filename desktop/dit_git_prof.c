#include "dit_git_prof.h"

#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* --- Internal buffer helpers --- */

typedef struct {
    char *buf;
    int32_t cap;
    int32_t len;
} OutBuf;

static int outbuf_append_bytes(OutBuf *ob, const char *data, size_t n) {
    if (!ob || !ob->buf || ob->cap <= 0 || ob->len < 0) {
        return -1;
    }
    if (n >= (size_t)(ob->cap - ob->len)) {
        return -1;
    }
    if (n > 0) {
        memcpy(ob->buf + ob->len, data, n);
        ob->len += (int32_t)n;
    }
    ob->buf[ob->len] = '\0';
    return 0;
}

static int outbuf_append_str(OutBuf *ob, const char *s) {
    return outbuf_append_bytes(ob, s, strlen(s));
}

static int outbuf_append_char(OutBuf *ob, char c) {
    return outbuf_append_bytes(ob, &c, 1);
}

static int outbuf_append_repeat(OutBuf *ob, char c, int32_t count) {
    int32_t i;
    if (count < 0 || !ob || !ob->buf || ob->cap <= 0 || ob->len < 0) {
        return -1;
    }
    if ((size_t)count >= (size_t)(ob->cap - ob->len)) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        ob->buf[ob->len + i] = c;
    }
    ob->len += count;
    ob->buf[ob->len] = '\0';
    return 0;
}

static int is_ascii_hex(unsigned char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

static int is_ascii_space_or_tab(unsigned char c) {
    return c == ' ' || c == '\t';
}

static unsigned char ascii_tolower(unsigned char c) {
    if (c >= 'A' && c <= 'Z') {
        return (unsigned char)(c + ('a' - 'A'));
    }
    return c;
}

static int starts_with_ci(const char *s, size_t s_len, const char *prefix) {
    size_t p_len = strlen(prefix);
    size_t i;
    if (s_len < p_len) {
        return 0;
    }
    for (i = 0; i < p_len; i++) {
        if (ascii_tolower((unsigned char)s[i]) != ascii_tolower((unsigned char)prefix[i])) {
            return 0;
        }
    }
    return 1;
}

static int is_valid_rebase_action(const char *action) {
    if (!action) {
        return 0;
    }
    return strcmp(action, "pick") == 0 ||
           strcmp(action, "reword") == 0 ||
           strcmp(action, "squash") == 0 ||
           strcmp(action, "drop") == 0;
}

/* --- 1. Advanced Git --- */

int32_t dit_git_rebase_plan(const char *todo_text,
                               const char *new_action,
                               int32_t line_idx,
                               char *out,
                               int32_t out_cap) {
    OutBuf ob;
    const char *p;
    int32_t cur_line = 0;
    int found = 0;

    if (!todo_text || !new_action || !out || out_cap <= 0 || line_idx < 0) {
        return -1;
    }
    if (!is_valid_rebase_action(new_action)) {
        return -1;
    }

    ob.buf = out;
    ob.cap = out_cap;
    ob.len = 0;
    out[0] = '\0';

    p = todo_text;
    while (*p != '\0') {
        const char *nl = strchr(p, '\n');
        const char *line_end = nl ? nl : (p + strlen(p));
        size_t line_len = (size_t)(line_end - p);
        int has_nl = (nl != NULL);

        if (cur_line == line_idx) {
            size_t lead = 0;
            size_t verb_end;

            found = 1;
            while (lead < line_len && is_ascii_space_or_tab((unsigned char)p[lead])) {
                lead++;
            }
            if (lead >= line_len || p[lead] == '#' || p[lead] == '\r') {
                return -1;
            }
            verb_end = lead;
            while (verb_end < line_len &&
                   !is_ascii_space_or_tab((unsigned char)p[verb_end]) &&
                   p[verb_end] != '\r') {
                verb_end++;
            }

            if (outbuf_append_bytes(&ob, p, lead) != 0) {
                return -1;
            }
            if (outbuf_append_str(&ob, new_action) != 0) {
                return -1;
            }
            if (outbuf_append_bytes(&ob, p + verb_end, line_len - verb_end) != 0) {
                return -1;
            }
        } else {
            if (outbuf_append_bytes(&ob, p, line_len) != 0) {
                return -1;
            }
        }

        if (has_nl) {
            if (outbuf_append_char(&ob, '\n') != 0) {
                return -1;
            }
            p = nl + 1;
        } else {
            p = line_end;
        }
        cur_line++;
    }

    if (!found) {
        return -1;
    }
    return ob.len;
}

int32_t dit_git_shelve_count(const char *stash_output) {
    const char *p;
    int32_t count = 0;

    if (!stash_output) {
        return 0;
    }

    p = stash_output;
    while (*p != '\0') {
        const char *nl = strchr(p, '\n');
        const char *line_end = nl ? nl : (p + strlen(p));
        size_t len = (size_t)(line_end - p);
        size_t start = 0;

        while (len > 0 && p[len - 1] == '\r') {
            len--;
        }
        while (start < len && is_ascii_space_or_tab((unsigned char)p[start])) {
            start++;
        }

        if (start < len) {
            const char *s = p + start;
            size_t s_len = len - start;
            int is_stash = (s_len >= 9 &&
                            strncmp(s, "stash@{", 7) == 0 &&
                            memchr(s + 7, '}', s_len - 7) != NULL);
            int is_shelve = starts_with_ci(s, s_len, "shelve");
            if (is_stash || is_shelve) {
                count++;
            }
        }

        if (nl) {
            p = nl + 1;
        } else {
            break;
        }
    }

    return count;
}

static void trim_slice(const char **ptr, size_t *len) {
    const char *s = *ptr;
    size_t n = *len;
    while (n > 0 && is_ascii_space_or_tab((unsigned char)s[0])) {
        s++;
        n--;
    }
    while (n > 0 && (is_ascii_space_or_tab((unsigned char)s[n - 1]) || s[n - 1] == '\r')) {
        n--;
    }
    *ptr = s;
    *len = n;
}

static int has_second_parent(const char *parents, size_t len) {
    size_t i = 0;
    /* First parent token is already trimmed at start. Find whitespace, then non-whitespace. */
    while (i < len && !is_ascii_space_or_tab((unsigned char)parents[i])) {
        i++;
    }
    while (i < len && is_ascii_space_or_tab((unsigned char)parents[i])) {
        i++;
    }
    return i < len;
}

int32_t dit_git_branch_graph(const char *log_lines,
                                char *out,
                                int32_t out_cap) {
    OutBuf ob;
    const char *p;

    if (!log_lines || !out || out_cap <= 0) {
        return -1;
    }

    ob.buf = out;
    ob.cap = out_cap;
    ob.len = 0;
    out[0] = '\0';

    p = log_lines;
    while (*p != '\0') {
        const char *nl = strchr(p, '\n');
        const char *line_end = nl ? nl : (p + strlen(p));
        const char *line = p;
        size_t line_len = (size_t)(line_end - p);
        const char *sep1;
        const char *sep2;
        const char *hash_p;
        const char *parent_p;
        const char *subj_p;
        size_t hash_len;
        size_t parent_len;
        size_t subj_len;

        trim_slice(&line, &line_len);
        if (line_len > 0) {
            sep1 = (const char *)memchr(line, '|', line_len);
            if (!sep1) {
                return -1;
            }
            sep2 = (const char *)memchr(sep1 + 1, '|',
                                        (size_t)((line + line_len) - (sep1 + 1)));
            if (!sep2) {
                return -1;
            }

            hash_p = line;
            hash_len = (size_t)(sep1 - line);
            trim_slice(&hash_p, &hash_len);

            parent_p = sep1 + 1;
            parent_len = (size_t)(sep2 - (sep1 + 1));
            trim_slice(&parent_p, &parent_len);

            subj_p = sep2 + 1;
            subj_len = (size_t)((line + line_len) - (sep2 + 1));
            trim_slice(&subj_p, &subj_len);

            if (outbuf_append_str(&ob, "* ") != 0 ||
                outbuf_append_bytes(&ob, hash_p, hash_len) != 0) {
                return -1;
            }
            if (subj_len > 0) {
                if (outbuf_append_char(&ob, ' ') != 0 ||
                    outbuf_append_bytes(&ob, subj_p, subj_len) != 0) {
                    return -1;
                }
            }
            if (outbuf_append_char(&ob, '\n') != 0) {
                return -1;
            }
            if (has_second_parent(parent_p, parent_len)) {
                if (outbuf_append_str(&ob, "|\\\n") != 0) {
                    return -1;
                }
            }
        }

        if (nl) {
            p = nl + 1;
        } else {
            break;
        }
    }

    return ob.len;
}

typedef struct {
    const char *ptr;
    size_t len;
    int exists;
} LineView;

static LineView next_line(const char **cursor) {
    LineView lv;
    const char *p = *cursor;
    const char *nl;
    size_t len;

    if (*p == '\0') {
        lv.ptr = p;
        lv.len = 0;
        lv.exists = 0;
        return lv;
    }

    nl = strchr(p, '\n');
    if (nl) {
        len = (size_t)(nl - p);
        *cursor = nl + 1;
    } else {
        len = strlen(p);
        *cursor = p + len;
    }
    if (len > 0 && p[len - 1] == '\r') {
        len--;
    }

    lv.ptr = p;
    lv.len = len;
    lv.exists = 1;
    return lv;
}

static int line_eq(LineView a, LineView b) {
    if (a.exists != b.exists) {
        return 0;
    }
    if (a.len != b.len) {
        return 0;
    }
    if (a.len == 0) {
        return 1;
    }
    return memcmp(a.ptr, b.ptr, a.len) == 0;
}

static int emit_line(OutBuf *ob, LineView lv) {
    if (!lv.exists) {
        return 0;
    }
    if (outbuf_append_bytes(ob, lv.ptr, lv.len) != 0) {
        return -1;
    }
    return outbuf_append_char(ob, '\n');
}

int32_t dit_git_3way_merge(const char *base,
                              const char *ours,
                              const char *theirs,
                              char *out,
                              int32_t out_cap) {
    OutBuf ob;
    const char *bp = base;
    const char *op = ours;
    const char *tp = theirs;
    int32_t conflicts = 0;

    if (!base || !ours || !theirs || !out || out_cap <= 0) {
        return -1;
    }

    ob.buf = out;
    ob.cap = out_cap;
    ob.len = 0;
    out[0] = '\0';

    while (*bp != '\0' || *op != '\0' || *tp != '\0') {
        LineView bl = next_line(&bp);
        LineView ol = next_line(&op);
        LineView tl = next_line(&tp);

        if (line_eq(ol, tl)) {
            if (emit_line(&ob, ol) != 0) {
                return -1;
            }
        } else if (line_eq(ol, bl)) {
            if (emit_line(&ob, tl) != 0) {
                return -1;
            }
        } else if (line_eq(tl, bl)) {
            if (emit_line(&ob, ol) != 0) {
                return -1;
            }
        } else {
            conflicts++;
            if (outbuf_append_str(&ob, "<<<<<<< OURS\n") != 0 ||
                emit_line(&ob, ol) != 0 ||
                outbuf_append_str(&ob, "=======\n") != 0 ||
                emit_line(&ob, tl) != 0 ||
                outbuf_append_str(&ob, ">>>>>>> THEIRS\n") != 0) {
                return -1;
            }
        }
    }

    return conflicts;
}

int32_t dit_git_cherry_pick_cmd(const char *commit_sha,
                                   char *out,
                                   int32_t out_cap) {
    size_t len;
    size_t i;
    int written;

    if (!commit_sha || !out || out_cap <= 0) {
        return -1;
    }

    len = strlen(commit_sha);
    if (len < 7 || len > 40) {
        return -1;
    }
    for (i = 0; i < len; i++) {
        if (!is_ascii_hex((unsigned char)commit_sha[i])) {
            return -1;
        }
    }

    written = snprintf(out, (size_t)out_cap, "git cherry-pick %s", commit_sha);
    if (written < 0 || written >= out_cap) {
        return -1;
    }
    return (int32_t)written;
}

/* --- 2. CPU Profiler & Memory Inspector --- */

int32_t dit_prof_record(DitProfFrame *frames,
                           int32_t *count,
                           int32_t max_frames,
                           const char *name,
                           int32_t self_ms,
                           int32_t alloc_bytes) {
    char trunc_name[48];
    size_t n_len;
    int32_t i;
    int32_t idx;

    if (!frames || !count || !name || name[0] == '\0' ||
        max_frames <= 0 || *count < 0 || *count > max_frames ||
        self_ms < 0 || alloc_bytes < 0) {
        return -1;
    }

    n_len = strlen(name);
    if (n_len >= sizeof(trunc_name)) {
        n_len = sizeof(trunc_name) - 1;
    }
    memcpy(trunc_name, name, n_len);
    trunc_name[n_len] = '\0';

    for (i = 0; i < *count; i++) {
        if (strcmp(frames[i].name, trunc_name) == 0) {
            frames[i].self_ms += self_ms;
            frames[i].total_ms += self_ms;
            frames[i].alloc_bytes += alloc_bytes;
            return i;
        }
    }

    if (*count >= max_frames) {
        return -1;
    }

    idx = *count;
    memcpy(frames[idx].name, trunc_name, n_len + 1);
    frames[idx].self_ms = self_ms;
    frames[idx].total_ms = self_ms;
    frames[idx].alloc_bytes = alloc_bytes;
    (*count)++;
    return idx;
}

int32_t dit_prof_total_alloc(const DitProfFrame *frames, int32_t count) {
    int64_t sum = 0;
    int32_t i;

    if (!frames || count <= 0) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        sum += (int64_t)frames[i].alloc_bytes;
    }
    if (sum > (int64_t)INT32_MAX) {
        return INT32_MAX;
    }
    if (sum < (int64_t)INT32_MIN) {
        return INT32_MIN;
    }
    return (int32_t)sum;
}

int32_t dit_prof_render_flame(const DitProfFrame *frames,
                                 int32_t count,
                                 int32_t width,
                                 char *out,
                                 int32_t out_cap) {
    OutBuf ob;
    int32_t max_ms = 0;
    int32_t i;
    char tail[128];

    if (!out || out_cap <= 0 || count < 0 || (count > 0 && !frames)) {
        return -1;
    }

    ob.buf = out;
    ob.cap = out_cap;
    ob.len = 0;
    out[0] = '\0';

    if (count == 0) {
        return 0;
    }

    if (width < 4) {
        width = 4;
    }
    if (width > 120) {
        width = 120;
    }

    for (i = 0; i < count; i++) {
        if (frames[i].total_ms > max_ms) {
            max_ms = frames[i].total_ms;
        }
    }

    for (i = 0; i < count; i++) {
        int32_t filled = 0;
        int n_tail;

        if (max_ms > 0 && frames[i].total_ms > 0) {
            filled = (int32_t)(((int64_t)frames[i].total_ms * width) / max_ms);
            if (filled == 0) {
                filled = 1;
            }
            if (filled > width) {
                filled = width;
            }
        }

        if (outbuf_append_char(&ob, '[') != 0 ||
            outbuf_append_repeat(&ob, '#', filled) != 0 ||
            outbuf_append_repeat(&ob, '.', width - filled) != 0 ||
            outbuf_append_char(&ob, ']') != 0) {
            return -1;
        }

        n_tail = snprintf(tail, sizeof(tail), " %s %dms (%dB)\n",
                          frames[i].name,
                          (int)frames[i].total_ms,
                          (int)frames[i].alloc_bytes);
        if (n_tail < 0 || (size_t)n_tail >= sizeof(tail)) {
            return -1;
        }
        if (outbuf_append_bytes(&ob, tail, (size_t)n_tail) != 0) {
            return -1;
        }
    }

    return ob.len;
}
