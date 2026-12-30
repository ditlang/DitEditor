#ifndef DIT_AI_EDIT_H
#define DIT_AI_EDIT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. Multi-line Next Edit Prediction
 * ============================================================================ */

/**
 * Scans `src` starting at 1-based `cursor_line` for a heuristic next-edit
 * location (TODO, FIXME, empty/unclosed `{}` stub, or function declaration
 * prototype) and writes the suggested replacement/continuation line(s) into
 * `out_suggestion` and the 1-based target line into `*out_target_line`.
 * Returns 1 if a prediction was found, 0 if none, or -1 on error.
 */
int32_t dit_ai_predict_next_edit(const char *src,
                                 int32_t cursor_line,
                                 int32_t *out_target_line,
                                 char *out_suggestion,
                                 int32_t out_cap);

/* ============================================================================
 * 2. Inline Edit (Ctrl+K) Diff Preview & Accept/Reject
 * ============================================================================ */

/**
 * Produces a line-by-line inline diff using:
 *   "- <old>\n" for removed lines
 *   "+ <new>\n" for added lines
 *   "  <same>\n" for unchanged lines
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_ai_inline_diff(const char *before,
                           const char *after,
                           char *out_diff,
                           int32_t out_cap);

/**
 * Copies `after` into `out` if `accept != 0`, otherwise copies `before`.
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_ai_apply_hunk(const char *before,
                          const char *after,
                          int32_t accept,
                          char *out,
                          int32_t out_cap);

/* ============================================================================
 * 3. Checkpoints / Instant Rollback
 * ============================================================================ */

#define DIT_CKPT_MAX 8
#define DIT_CKPT_BUF 2048

typedef struct {
    char label[32];
    char text[DIT_CKPT_BUF];
    int32_t len;
} DitCheckpoint;

typedef struct {
    DitCheckpoint items[DIT_CKPT_MAX];
    int32_t count;
} DitCheckpointRing;

void dit_ckpt_init(DitCheckpointRing *ring);

/**
 * Saves a checkpoint with `label` and `text`. If the ring is full, the oldest
 * entry is shifted out.
 * Returns the new checkpoint count, or -1 on error.
 */
int32_t dit_ckpt_save(DitCheckpointRing *ring,
                      const char *label,
                      const char *text);

/**
 * Copies checkpoint text at `idx` into `out`.
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_ckpt_restore(const DitCheckpointRing *ring,
                         int32_t idx,
                         char *out,
                         int32_t out_cap);

/* ============================================================================
 * 4. Rules & Context Mentions
 * ============================================================================ */

#define DIT_MENTION_FILE     (1 << 0)
#define DIT_MENTION_DOCS     (1 << 1)
#define DIT_MENTION_GIT      (1 << 2)
#define DIT_MENTION_WEB      (1 << 3)
#define DIT_MENTION_CODEBASE (1 << 4)

/**
 * Returns a bitmask of detected @file, @docs, @git, @web, and @codebase
 * mentions in `prompt` (case-insensitive, word-boundary aware).
 */
int32_t dit_ai_parse_mentions(const char *prompt);

/**
 * Reads `<workspace_dir>/.diteditor/rules.md` or falls back to
 * `<workspace_dir>/.cursor/rules`.
 * Returns the number of bytes read, 0 if neither file exists, or -1 on error.
 */
int32_t dit_ai_load_rules(const char *workspace_dir,
                          char *out_rules,
                          int32_t out_cap);

/* ============================================================================
 * 5. Terminal Auto-Fix Prompt Builder
 * ============================================================================ */

/**
 * Extracts lines containing "error", "FAIL", "undefined", or "fatal"
 * (case-insensitive) and wraps them into:
 *   "Fix the following build/test errors:\n..."
 * Returns the number of bytes written, 0 if no errors were detected,
 * or -1 on error.
 */
int32_t dit_ai_terminal_autofix_prompt(const char *term_output,
                                       char *out_prompt,
                                       int32_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* DIT_AI_EDIT_H */
