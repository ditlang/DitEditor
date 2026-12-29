/* DitEditor / desktop/tui_main.h
 * Portable C99 bridge connecting the pure-Dit editor engine with file I/O,
 * file-watcher revision checks, session/hot-exit tracking, and status display.
 */
#ifndef DIT_TUI_MAIN_H
#define DIT_TUI_MAIN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Opens `path`, allocates a pure-Dit gap buffer (`dit_f10`), inserts its bytes
 * (`dit_f15`), initializes a file watcher with mtime/size (`dit_f219`),
 * initializes a session (`dit_f215`), and updates tabs (`dit_f216(sess, 1, 0)`).
 * Returns the number of bytes loaded, or -1 on error.
 */
int dit_tui_load_file_to_buf(const char *path, int32_t *out_buf, int32_t *out_watcher, int32_t *out_session);

/**
 * Checks current mtime/size of `path` against `watcher` via `dit_f220`.
 * If changed, acknowledges with `dit_f221` and returns 1.
 * Returns 0 if unchanged, or -1 on stat/argument error.
 */
int dit_tui_check_reload(const char *path, int32_t watcher);

/**
 * Renders a single-line status string showing filename, line count (`dit_f20`),
 * byte count (`dit_f14`), cursor position (`dit_f24+1`, `dit_f25+1`), hot-exit
 * flag (`dit_f218`), and ANSI color codes when `dit_tui_supports_ansi()` is 1.
 * Returns the number of bytes written (excluding NUL), or -1 on error/truncation.
 */
int dit_tui_render_status(const char *path, int32_t buf, int32_t session, char *out, int out_cap);

#ifdef __cplusplus
}
#endif

#endif /* DIT_TUI_MAIN_H */
