#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "lsp_client.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

static int dit_lsp_ascii_casecmp_n(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int ca = tolower((unsigned char)a[i]);
        int cb = tolower((unsigned char)b[i]);
        if (ca != cb) {
            return ca - cb;
        }
        if (ca == '\0') {
            return 0;
        }
    }
    return 0;
}

int dit_lsp_format_frame(const char *json, char *out, int out_cap) {
    if (!json || !out || out_cap <= 0) {
        return -1;
    }

    size_t len = strlen(json);
    int header_len = snprintf(out, (size_t)out_cap, "Content-Length: %zu\r\n\r\n", len);
    if (header_len < 0 || (size_t)header_len >= (size_t)out_cap) {
        return -1;
    }

    size_t rem = (size_t)out_cap - (size_t)header_len;
    if (len >= rem || len > (size_t)(INT_MAX - header_len)) {
        return -1;
    }

    memcpy(out + header_len, json, len);
    out[(size_t)header_len + len] = '\0';
    return header_len + (int)len;
}

int dit_lsp_parse_content_length(const char *header) {
    static const char key[] = "content-length";
    const size_t key_len = sizeof(key) - 1;

    if (!header) {
        return -1;
    }

    const char *p = header;
    while (*p != '\0') {
        const char *line = p;
        while (*p != '\0' && *p != '\r' && *p != '\n') {
            p++;
        }
        size_t line_len = (size_t)(p - line);

        /* Advance past line ending. */
        if (*p == '\r' && p[1] == '\n') {
            p += 2;
        } else if (*p == '\r' || *p == '\n') {
            p += 1;
        }

        /* Skip leading horizontal whitespace. */
        size_t pos = 0;
        while (pos < line_len && (line[pos] == ' ' || line[pos] == '\t')) {
            pos++;
        }

        if (line_len - pos < key_len) {
            continue;
        }
        if (dit_lsp_ascii_casecmp_n(line + pos, key, key_len) != 0) {
            continue;
        }
        pos += key_len;

        /* Optional whitespace before ':'. */
        while (pos < line_len && (line[pos] == ' ' || line[pos] == '\t')) {
            pos++;
        }
        if (pos >= line_len || line[pos] != ':') {
            continue;
        }
        pos++;

        /* Optional whitespace after ':'. */
        while (pos < line_len && (line[pos] == ' ' || line[pos] == '\t')) {
            pos++;
        }

        /* Parse non-negative base-10 integer with overflow check. */
        if (pos >= line_len || !isdigit((unsigned char)line[pos])) {
            return -1;
        }
        int value = 0;
        while (pos < line_len && isdigit((unsigned char)line[pos])) {
            int digit = line[pos] - '0';
            if (value > (INT_MAX - digit) / 10) {
                return -1;
            }
            value = value * 10 + digit;
            pos++;
        }

        /* Reject trailing non-whitespace characters on the header line. */
        while (pos < line_len && (line[pos] == ' ' || line[pos] == '\t')) {
            pos++;
        }
        if (pos != line_len) {
            return -1;
        }

        return value;
    }

    return -1;
}

#if defined(_WIN32)

int dit_lsp_spawn(DitLspProc *proc, const char *cmd, char *const argv[]) {
    (void)proc;
    (void)cmd;
    (void)argv;
    return -1;
}

int dit_lsp_write_frame(DitLspProc *proc, const char *json) {
    (void)proc;
    (void)json;
    return -1;
}

int dit_lsp_read_frame(DitLspProc *proc, char *out, int out_cap) {
    (void)proc;
    if (out && out_cap > 0) {
        out[0] = '\0';
    }
    return -1;
}

int dit_lsp_close(DitLspProc *proc) {
    (void)proc;
    return -1;
}

#else

static ssize_t dit_lsp_read_byte(int fd, char *ch) {
    ssize_t n;
    do {
        n = read(fd, ch, 1);
    } while (n < 0 && errno == EINTR);
    return n;
}

int dit_lsp_spawn(DitLspProc *proc, const char *cmd, char *const argv[]) {
    if (!proc || !cmd || cmd[0] == '\0') {
        return -1;
    }

    proc->in_fd = -1;
    proc->out_fd = -1;
    proc->pid = -1;
    proc->active = 0;

    int to_child[2];
    int from_child[2];

    if (pipe(to_child) == -1) {
        return -1;
    }
    if (pipe(from_child) == -1) {
        close(to_child[0]);
        close(to_child[1]);
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(to_child[0]);
        close(to_child[1]);
        close(from_child[0]);
        close(from_child[1]);
        return -1;
    }

    if (pid == 0) {
        close(to_child[1]);
        close(from_child[0]);

        if (dup2(to_child[0], STDIN_FILENO) == -1 ||
            dup2(from_child[1], STDOUT_FILENO) == -1) {
            _exit(127);
        }

        if (to_child[0] != STDIN_FILENO) {
            close(to_child[0]);
        }
        if (from_child[1] != STDOUT_FILENO) {
            close(from_child[1]);
        }

        if (argv) {
            execvp(cmd, argv);
        } else {
            char *default_argv[2];
            default_argv[0] = (char *)cmd;
            default_argv[1] = NULL;
            execvp(cmd, default_argv);
        }
        _exit(127);
    }

    close(to_child[0]);
    close(from_child[1]);

    proc->in_fd = to_child[1];
    proc->out_fd = from_child[0];
    proc->pid = (int)pid;
    proc->active = 1;
    return 0;
}

int dit_lsp_write_frame(DitLspProc *proc, const char *json) {
    if (!proc || !proc->active || proc->in_fd < 0 || !json) {
        return -1;
    }

    size_t json_len = strlen(json);
    if (json_len > (size_t)(INT_MAX - 64)) {
        return -1;
    }

    size_t cap = json_len + 64;
    char stack_buf[1024];
    char *buf = stack_buf;
    int allocated = 0;

    if (cap > sizeof(stack_buf)) {
        buf = (char *)malloc(cap);
        if (!buf) {
            return -1;
        }
        allocated = 1;
    }

    int frame_len = dit_lsp_format_frame(json, buf, (int)cap);
    if (frame_len < 0) {
        if (allocated) {
            free(buf);
        }
        return -1;
    }

    size_t total = 0;
    size_t target = (size_t)frame_len;
    while (total < target) {
        ssize_t n = write(proc->in_fd, buf + total, target - total);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (allocated) {
                free(buf);
            }
            return -1;
        }
        if (n == 0) {
            if (allocated) {
                free(buf);
            }
            return -1;
        }
        total += (size_t)n;
    }

    if (allocated) {
        free(buf);
    }
    return frame_len;
}

int dit_lsp_read_frame(DitLspProc *proc, char *out, int out_cap) {
    if (!proc || !proc->active || proc->out_fd < 0 || !out || out_cap <= 0) {
        return -1;
    }
    out[0] = '\0';

    char header[4096];
    size_t hlen = 0;

    for (;;) {
        if (hlen >= sizeof(header) - 1) {
            return -1;
        }
        char ch = '\0';
        ssize_t r = dit_lsp_read_byte(proc->out_fd, &ch);
        if (r <= 0) {
            return -1;
        }
        header[hlen++] = ch;

        if (hlen >= 4 &&
            header[hlen - 4] == '\r' &&
            header[hlen - 3] == '\n' &&
            header[hlen - 2] == '\r' &&
            header[hlen - 1] == '\n') {
            break;
        }
    }
    header[hlen] = '\0';

    int content_len = dit_lsp_parse_content_length(header);
    if (content_len < 0) {
        return -1;
    }

    int store_limit = out_cap - 1;
    int stored = 0;
    int remaining = content_len;
    char discard[256];

    while (remaining > 0) {
        char *dst;
        size_t chunk;
        if (stored < store_limit) {
            dst = out + stored;
            int space = store_limit - stored;
            chunk = (size_t)(remaining < space ? remaining : space);
        } else {
            dst = discard;
            chunk = (size_t)(remaining < (int)sizeof(discard) ? remaining : (int)sizeof(discard));
        }

        ssize_t n = read(proc->out_fd, dst, chunk);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            out[stored] = '\0';
            return -1;
        }
        if (n == 0) {
            out[stored] = '\0';
            return -1;
        }

        if (dst != discard) {
            stored += (int)n;
        }
        remaining -= (int)n;
    }

    out[stored] = '\0';
    return stored;
}

int dit_lsp_close(DitLspProc *proc) {
    if (!proc) {
        return -1;
    }

    if (proc->in_fd >= 0) {
        close(proc->in_fd);
        proc->in_fd = -1;
    }
    if (proc->out_fd >= 0) {
        close(proc->out_fd);
        proc->out_fd = -1;
    }

    int rc = 0;
    if (proc->pid > 0) {
        int status = 0;
        pid_t w;
        do {
            w = waitpid((pid_t)proc->pid, &status, 0);
        } while (w < 0 && errno == EINTR);
        if (w < 0 && errno != ECHILD) {
            rc = -1;
        }
        proc->pid = -1;
    }

    proc->active = 0;
    return rc;
}

#endif /* _WIN32 */
