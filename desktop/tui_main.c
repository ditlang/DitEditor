#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "tui_main.h"
#include "platform_tui.h"
#include "../src/dit_engine.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int dit_tui_stat_file(const char *path, int32_t *out_mtime, int32_t *out_size) {
#if defined(_WIN32)
    struct _stat st;
    if (_stat(path, &st) != 0) {
        return -1;
    }
#else
    struct stat st;
    if (stat(path, &st) != 0) {
        return -1;
    }
#endif
    *out_mtime = (int32_t)st.st_mtime;
    *out_size = (int32_t)st.st_size;
    return 0;
}

static const char *dit_tui_basename(const char *path) {
    const char *base;
    const char *p;
    if (!path || path[0] == '\0') {
        return "[untitled]";
    }
    base = path;
    for (p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    return (base[0] != '\0') ? base : path;
}

int dit_tui_load_file_to_buf(const char *path, int32_t *out_buf, int32_t *out_watcher, int32_t *out_session) {
    int32_t mtime = 0;
    int32_t size = 0;
    int32_t cap;
    int32_t buf;
    int32_t watcher;
    int32_t session;
    unsigned char chunk[4096];
    FILE *fp;
    int total = 0;
    size_t n;

    if (!path || !out_buf || !out_watcher || !out_session) {
        return -1;
    }

    if (dit_tui_stat_file(path, &mtime, &size) != 0) {
        return -1;
    }

    fp = fopen(path, "rb");
    if (!fp) {
        return -1;
    }

    cap = (size > 0 && size < INT32_MAX - 64) ? (size + 64) : 64;
    buf = dit_f10(cap);

    while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        size_t i;
        for (i = 0; i < n; ++i) {
            if (total == INT_MAX) {
                (void)fclose(fp);
                return -1;
            }
            (void)dit_f15(buf, (int32_t)chunk[i]);
            ++total;
        }
    }

    if (ferror(fp)) {
        (void)fclose(fp);
        return -1;
    }
    (void)fclose(fp);

    watcher = dit_f219(mtime, size);
    session = dit_f215();
    (void)dit_f216(session, 1, 0);

    *out_buf = buf;
    *out_watcher = watcher;
    *out_session = session;
    return total;
}

int dit_tui_check_reload(const char *path, int32_t watcher) {
    int32_t mtime = 0;
    int32_t size = 0;

    if (!path) {
        return -1;
    }

    if (dit_tui_stat_file(path, &mtime, &size) != 0) {
        return -1;
    }

    if (dit_f220(watcher, mtime, size) != 0) {
        (void)dit_f221(watcher, mtime, size);
        return 1;
    }
    return 0;
}

int dit_tui_render_status(const char *path, int32_t buf, int32_t session, char *out, int out_cap) {
    const char *name;
    int32_t lines;
    int32_t bytes;
    int32_t line;
    int32_t col;
    int32_t hot_exit;
    int n;

    if (!out || out_cap <= 0) {
        return -1;
    }

    name = dit_tui_basename(path);
    lines = dit_f20(buf);
    bytes = dit_f14(buf);
    line = dit_f24(buf) + 1;
    col = dit_f25(buf) + 1;
    hot_exit = dit_f218(session);

    if (dit_tui_supports_ansi()) {
        n = snprintf(
            out,
            (size_t)out_cap,
            "\033[1;36m%s\033[0m | %d lines | %d bytes | Ln %d, Col %d | %s%s\033[0m",
            name,
            (int)lines,
            (int)bytes,
            (int)line,
            (int)col,
            hot_exit ? "\033[33m" : "\033[32m",
            hot_exit ? "hot-exit:on" : "hot-exit:off"
        );
    } else {
        n = snprintf(
            out,
            (size_t)out_cap,
            "%s | %d lines | %d bytes | Ln %d, Col %d | %s",
            name,
            (int)lines,
            (int)bytes,
            (int)line,
            (int)col,
            hot_exit ? "hot-exit:on" : "hot-exit:off"
        );
    }

    if (n < 0 || n >= out_cap) {
        return -1;
    }
    return n;
}
