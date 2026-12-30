#ifndef DIT_GIT_PROF_H
#define DIT_GIT_PROF_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- 1. Advanced Git --- */

/**
 * Updates the action verb ("pick", "reword", "squash", or "drop") on 0-based
 * line_idx in an interactive rebase todo text while preserving the rest of the
 * line and all other lines.
 * Returns written length (excluding trailing NUL), or -1 on error/overflow.
 */
int32_t dit_git_rebase_plan(const char *todo_text,
                               const char *new_action,
                               int32_t line_idx,
                               char *out,
                               int32_t out_cap);

/**
 * Counts non-empty stash@{...} / shelve lines in stash_output.
 * Returns count >= 0.
 */
int32_t dit_git_shelve_count(const char *stash_output);

/**
 * Renders an ASCII commit graph from newline-separated "hash|parent|subject"
 * entries. Normal commits render as "* <hash> <subject>"; merge commits
 * (parent field containing a second parent) also emit a "|\\" line.
 * Returns written length (excluding trailing NUL), or -1 on error/overflow.
 */
int32_t dit_git_branch_graph(const char *log_lines,
                                char *out,
                                int32_t out_cap);

/**
 * Performs a line-by-line 3-way merge of base, ours, and theirs into out:
 *   - If ours == theirs -> keep ours.
 *   - Else if ours == base -> take theirs.
 *   - Else if theirs == base -> take ours.
 *   - Else -> emit conflict block with <<<<<<< OURS / ======= / >>>>>>> THEIRS.
 * Returns the number of conflicts (>= 0), or -1 on error/overflow.
 */
int32_t dit_git_3way_merge(const char *base,
                              const char *ours,
                              const char *theirs,
                              char *out,
                              int32_t out_cap);

/**
 * Validates commit_sha is 7..40 ASCII hex characters and formats
 * "git cherry-pick <sha>" into out.
 * Returns written length (excluding trailing NUL), or -1 on error/overflow.
 */
int32_t dit_git_cherry_pick_cmd(const char *commit_sha,
                                   char *out,
                                   int32_t out_cap);

/* --- 2. CPU Profiler & Memory Inspector --- */

typedef struct {
    char name[48];
    int32_t self_ms;
    int32_t total_ms;
    int32_t alloc_bytes;
} DitProfFrame;

/**
 * Accumulates self_ms, total_ms, and alloc_bytes if name already exists in
 * frames[0..*count-1], otherwise appends a new frame.
 * Returns the frame index, or -1 if invalid or full.
 */
int32_t dit_prof_record(DitProfFrame *frames,
                           int32_t *count,
                           int32_t max_frames,
                           const char *name,
                           int32_t self_ms,
                           int32_t alloc_bytes);

/**
 * Sums alloc_bytes across frames[0..count-1].
 */
int32_t dit_prof_total_alloc(const DitProfFrame *frames, int32_t count);

/**
 * Renders an ASCII CPU flamegraph into out showing [####...] bars scaled
 * proportionally to total_ms against the max frame, plus frame name, ms,
 * and alloc bytes.
 * Returns written length (excluding trailing NUL), or -1 on error/overflow.
 */
int32_t dit_prof_render_flame(const DitProfFrame *frames,
                                 int32_t count,
                                 int32_t width,
                                 char *out,
                                 int32_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* DIT_GIT_PROF_H */
