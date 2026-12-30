#ifndef DIT_WORKSPACE_EXT_H
#define DIT_WORKSPACE_EXT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Returns a localized UI label for the given locale and key.
 * Supported locales: 0 = English ("en"), 1 = Indonesian ("id"), 2 = Japanese ("ja").
 * Supported keys: "explorer", "terminal", "debug", "tasks", "merge", "ai",
 * "problems", "save", "ready", "trusted", "restricted".
 * Falls back to English (0) if locale is out of range, or returns key if unknown.
 * Returns "" if key is NULL.
 */
const char *dit_i18n_label(int32_t locale, const char *key);

/**
 * Formats a concise, bounded, NUL-terminated screen-reader announcement into out.
 * Known role keys are localized via dit_i18n_label().
 * Returns the number of bytes written (excluding the trailing NUL), or -1 on error.
 */
int dit_a11y_announce(char *out, int out_cap, int32_t locale, const char *role, const char *value);

/**
 * Lightweight extension manifest validator.
 * Checks that the top-level JSON object contains non-empty string values for
 * the "name", "version", and "main" keys.
 * Returns 1 if valid, 0 if invalid.
 */
int dit_ext_validate_manifest(const char *json);

/**
 * Counts folder entries ("path" keys) in a .code-workspace JSON string.
 * Returns a count >= 0.
 */
int dit_ws_count_folders(const char *code_workspace_json);

/**
 * Writes a hot-exit session state JSON file to path:
 *   {"activeTab":N,"line":N,"col":N,"scrollY":N}\n
 * Returns 0 on success, -1 on error.
 */
int dit_session_save_state(const char *path,
                           int32_t active_tab,
                           int32_t cursor_line,
                           int32_t cursor_col,
                           int32_t scroll_y);

/**
 * Reads and parses a session state JSON file created by dit_session_save_state().
 * Returns 0 on success, -1 on error.
 */
int dit_session_load_state(const char *path,
                           int32_t *active_tab,
                           int32_t *cursor_line,
                           int32_t *cursor_col,
                           int32_t *scroll_y);

#ifdef __cplusplus
}
#endif

#endif /* DIT_WORKSPACE_EXT_H */
