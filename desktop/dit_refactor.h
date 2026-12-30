#ifndef DIT_REFACTOR_H
#define DIT_REFACTOR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Detects unreachable non-empty, non-closing-brace lines immediately following
 * `return `, `return;`, `break;`, or `continue;` at the same line flow before
 * `}` or `case `/`default:`.
 * Writes 1-based line numbers into `out_lines` (bounded by `max_lines`).
 * Returns the total count of unreachable lines found.
 */
int32_t dit_dead_code_scan(const char *src, int32_t *out_lines, int32_t max_lines);

/**
 * Tracks simple variable names assigned `NULL` (e.g. `foo = NULL;`) and flags
 * subsequent `foo->` or `*foo` dereference lines unless `foo != NULL` or
 * `if (foo)` appears before it.
 * Writes 1-based line numbers into `out_lines` (bounded by `max_lines`).
 * Returns the total count of flagged lines found.
 */
int32_t dit_nullability_scan(const char *src, int32_t *out_lines, int32_t max_lines);

/**
 * Finds `<fn_name>(` in `src` and replaces the content inside `(...)` with
 * `new_params`.
 * Returns the written length (excluding NUL), or -1 if not found or on error.
 */
int32_t dit_change_signature(const char *src,
                                const char *fn_name,
                                const char *new_params,
                                char *out,
                                int32_t out_cap);

/**
 * Scans lines containing `(` and `)` followed by `{` (excluding `if`, `for`,
 * `while`, `switch`) and emits a clean interface/header declaration block named
 * `iface_name` with each signature terminated by `;`.
 * Returns the written length (excluding NUL), or -1 on error / buffer too small.
 */
int32_t dit_extract_interface(const char *src,
                                 const char *iface_name,
                                 char *out,
                                 int32_t out_cap);

/**
 * Finds a simple declaration/assignment `<var_name> = <expr>;`, strips that
 * line, and replaces subsequent whole-word occurrences of `<var_name>` with
 * `(<expr>)`.
 * Returns the written length (excluding NUL), or -1 if not found or on error.
 */
int32_t dit_inline_var(const char *src,
                          const char *var_name,
                          char *out,
                          int32_t out_cap);

/**
 * Structural Search & Replace supporting `$VAR$` metavariable capture
 * (e.g. pattern `foo($X$)` matching `foo(a + 1)` replaced with `bar($X$, 0)`
 * produces `bar(a + 1, 0)`).
 * Returns the written length (excluding NUL), or -1 on error / buffer too small.
 */
int32_t dit_ssr_replace(const char *src,
                           const char *pattern,
                           const char *replacement,
                           char *out,
                           int32_t out_cap);

/**
 * Checks for common unimported symbols and writes the corresponding import
 * directive into `out_import`.
 * Returns 1 if a missing import was written, 0 if none found, -1 on error.
 */
int32_t dit_find_missing_import(const char *src, char *out_import, int32_t out_cap);

/**
 * Expands postfix templates:
 *   <expr>.if      -> if (<expr>) { }
 *   <expr>.for     -> for (int i = 0; i < <expr>_len; i++) { }
 *   <expr>.ret     -> return <expr>;
 *   <expr>.notnull -> if (<expr> != NULL) { }
 *   <expr>.log     -> printf("%s\n", <expr>);
 * Returns written length if expanded, 0 if no known suffix, -1 on error.
 */
int32_t dit_postfix_expand(const char *expr_with_suffix, char *out, int32_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* DIT_REFACTOR_H */
