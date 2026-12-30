#include "runtime_bridge.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define DIT_RT_IS_SEP(c) ((c) == '/' || (c) == '\\')
#else
#define DIT_RT_IS_SEP(c) ((c) == '/')
#endif

typedef struct {
    char *data;
    int cap;
    int pos;
    int overflow;
} rt_buf_t;

static void rt_buf_init(rt_buf_t *b, char *out, int out_cap) {
    b->data = out;
    b->cap = out_cap;
    b->pos = 0;
    b->overflow = (out == NULL || out_cap <= 0) ? 1 : 0;
}

static void rt_buf_putc(rt_buf_t *b, char c) {
    if (b->overflow) {
        return;
    }
    if (b->pos + 1 >= b->cap) {
        b->overflow = 1;
        return;
    }
    b->data[b->pos++] = c;
}

static void rt_buf_puts(rt_buf_t *b, const char *s) {
    if (b->overflow || s == NULL) {
        return;
    }
    while (*s != '\0') {
        rt_buf_putc(b, *s++);
    }
}

static void rt_buf_append_json_escaped(rt_buf_t *b, const char *s) {
    static const char hex[] = "0123456789abcdef";
    const unsigned char *p = (const unsigned char *)s;

    if (b->overflow || p == NULL) {
        return;
    }
    while (*p != '\0') {
        unsigned char c = *p++;
        switch (c) {
            case '"':
                rt_buf_puts(b, "\\\"");
                break;
            case '\\':
                rt_buf_puts(b, "\\\\");
                break;
            case '\b':
                rt_buf_puts(b, "\\b");
                break;
            case '\f':
                rt_buf_puts(b, "\\f");
                break;
            case '\n':
                rt_buf_puts(b, "\\n");
                break;
            case '\r':
                rt_buf_puts(b, "\\r");
                break;
            case '\t':
                rt_buf_puts(b, "\\t");
                break;
            default:
                if (c < 0x20) {
                    rt_buf_puts(b, "\\u00");
                    rt_buf_putc(b, hex[(c >> 4) & 0x0F]);
                    rt_buf_putc(b, hex[c & 0x0F]);
                } else {
                    rt_buf_putc(b, (char)c);
                }
                break;
        }
    }
}

static int rt_buf_finish(rt_buf_t *b) {
    if (b->overflow) {
        if (b->data != NULL && b->cap > 0) {
            b->data[0] = '\0';
        }
        return -1;
    }
    b->data[b->pos] = '\0';
    return b->pos;
}

static char rt_ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

static int rt_streq_ci(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (rt_ascii_lower(*a) != rt_ascii_lower(*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0') ? 1 : 0;
}

static const char *rt_file_ext(const char *path) {
    const char *base;
    const char *dot;
    const char *p;

    if (path == NULL) {
        return NULL;
    }

    base = path;
    for (p = path; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }

    dot = NULL;
    for (p = base; *p != '\0'; p++) {
        if (*p == '.') {
            dot = p;
        }
    }

    if (dot == NULL || dot == base || dot[1] == '\0') {
        return NULL;
    }
    return dot;
}

static int rt_is_hex_digit(char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

const char *dit_rt_detect_lang_server(const char *path) {
    const char *ext = rt_file_ext(path);
    if (ext == NULL) {
        return NULL;
    }

    if (rt_streq_ci(ext, ".c") || rt_streq_ci(ext, ".h") ||
        rt_streq_ci(ext, ".cpp") || rt_streq_ci(ext, ".hpp") ||
        rt_streq_ci(ext, ".m") || rt_streq_ci(ext, ".mm")) {
        return "clangd";
    }
    if (rt_streq_ci(ext, ".py")) {
        return "pyright-langserver";
    }
    if (rt_streq_ci(ext, ".rs")) {
        return "rust-analyzer";
    }
    if (rt_streq_ci(ext, ".ts") || rt_streq_ci(ext, ".tsx") ||
        rt_streq_ci(ext, ".js") || rt_streq_ci(ext, ".jsx")) {
        return "typescript-language-server";
    }
    if (rt_streq_ci(ext, ".go")) {
        return "gopls";
    }
    if (rt_streq_ci(ext, ".dt")) {
        return "dit-lsp";
    }
    return NULL;
}

const char *dit_rt_detect_formatter(const char *path) {
    const char *ext = rt_file_ext(path);
    if (ext == NULL) {
        return NULL;
    }

    if (rt_streq_ci(ext, ".c") || rt_streq_ci(ext, ".h") ||
        rt_streq_ci(ext, ".cpp") || rt_streq_ci(ext, ".m") ||
        rt_streq_ci(ext, ".mm")) {
        return "clang-format";
    }
    if (rt_streq_ci(ext, ".py")) {
        return "ruff";
    }
    if (rt_streq_ci(ext, ".rs")) {
        return "rustfmt";
    }
    if (rt_streq_ci(ext, ".ts") || rt_streq_ci(ext, ".tsx") ||
        rt_streq_ci(ext, ".js") || rt_streq_ci(ext, ".jsx")) {
        return "prettier";
    }
    if (rt_streq_ci(ext, ".go")) {
        return "gofmt";
    }
    return NULL;
}

int dit_rt_lsp_init_payload(const char *root_uri, char *out, int out_cap) {
    rt_buf_t b;

    if (out == NULL || out_cap <= 0) {
        return -1;
    }

    rt_buf_init(&b, out, out_cap);
    rt_buf_puts(&b, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"processId\":null,\"rootUri\":");
    if (root_uri != NULL && root_uri[0] != '\0') {
        rt_buf_putc(&b, '"');
        rt_buf_append_json_escaped(&b, root_uri);
        rt_buf_putc(&b, '"');
    } else {
        rt_buf_puts(&b, "null");
    }
    rt_buf_puts(&b, ",\"capabilities\":{}}}");
    return rt_buf_finish(&b);
}

int dit_rt_ai_ollama_payload(const char *model, const char *prompt, char *out, int out_cap) {
    rt_buf_t b;

    if (model == NULL || prompt == NULL || out == NULL || out_cap <= 0) {
        return -1;
    }

    rt_buf_init(&b, out, out_cap);
    rt_buf_puts(&b, "{\"model\":\"");
    rt_buf_append_json_escaped(&b, model);
    rt_buf_puts(&b, "\",\"prompt\":\"");
    rt_buf_append_json_escaped(&b, prompt);
    rt_buf_puts(&b, "\",\"stream\":false}");
    return rt_buf_finish(&b);
}

int dit_rt_convert_eol(const char *src, int to_crlf, char *out, int out_cap) {
    rt_buf_t b;
    const char *p;

    if (src == NULL || out == NULL || out_cap <= 0) {
        return -1;
    }

    rt_buf_init(&b, out, out_cap);
    for (p = src; *p != '\0'; p++) {
        if (*p == '\r') {
            if (p[1] == '\n') {
                p++;
            }
            if (to_crlf) {
                rt_buf_putc(&b, '\r');
            }
            rt_buf_putc(&b, '\n');
        } else if (*p == '\n') {
            if (to_crlf) {
                rt_buf_putc(&b, '\r');
            }
            rt_buf_putc(&b, '\n');
        } else {
            rt_buf_putc(&b, *p);
        }
        if (b.overflow) {
            break;
        }
    }
    return rt_buf_finish(&b);
}

int dit_rt_git_branch(const char *repo_dir, char *out, int out_cap) {
    static const char heads_prefix[] = "ref: refs/heads/";
    static const char ref_prefix[] = "ref: ";
    const size_t heads_len = sizeof(heads_prefix) - 1;
    const size_t ref_len = sizeof(ref_prefix) - 1;

    char head_path[1024];
    char line[512];
    rt_buf_t pb;
    FILE *fp;
    size_t dir_len;
    size_t len;
    const char *src;
    size_t copy_len;

    if (repo_dir == NULL || repo_dir[0] == '\0' || out == NULL || out_cap <= 1) {
        return -1;
    }

    dir_len = strlen(repo_dir);
    rt_buf_init(&pb, head_path, (int)sizeof(head_path));
    rt_buf_puts(&pb, repo_dir);
    if (!DIT_RT_IS_SEP(repo_dir[dir_len - 1])) {
        rt_buf_putc(&pb, '/');
    }
    rt_buf_puts(&pb, ".git/HEAD");
    if (rt_buf_finish(&pb) < 0) {
        return -1;
    }

    fp = fopen(head_path, "rb");
    if (fp == NULL) {
        return -1;
    }

    if (fgets(line, (int)sizeof(line), fp) == NULL) {
        fclose(fp);
        return -1;
    }
    fclose(fp);

    len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' ||
                       line[len - 1] == ' ' || line[len - 1] == '\t')) {
        line[--len] = '\0';
    }
    if (len == 0) {
        return -1;
    }

    if (len > heads_len && strncmp(line, heads_prefix, heads_len) == 0) {
        src = line + heads_len;
        copy_len = strlen(src);
    } else if (len > ref_len && strncmp(line, ref_prefix, ref_len) == 0) {
        src = line + ref_len;
        copy_len = strlen(src);
    } else {
        size_t i;
        if (len < 7) {
            return -1;
        }
        for (i = 0; i < len; i++) {
            if (!rt_is_hex_digit(line[i])) {
                return -1;
            }
        }
        src = line;
        copy_len = 7;
    }

    if (copy_len == 0 || copy_len >= (size_t)out_cap) {
        out[0] = '\0';
        return -1;
    }

    memcpy(out, src, copy_len);
    out[copy_len] = '\0';
    return 0;
}
