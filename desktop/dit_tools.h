#ifndef DIT_TOOLS_H
#define DIT_TOOLS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. Built-in Database & SQL Client
 * ============================================================================ */

/**
 * Compares two newline- or comma-separated column lists (or CREATE TABLE bodies)
 * and writes "+ <col>\n" for added columns and "- <col>\n" for removed columns
 * into out.
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_sql_schema_diff(const char *schema_a,
                               const char *schema_b,
                               char *out,
                               int32_t out_cap);

/**
 * Recognizes SHOW TABLES, SELECT, INSERT, and CREATE TABLE (case-insensitive)
 * and writes a clean ASCII table or status preview into out.
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_sql_exec_preview(const char *query, char *out, int32_t out_cap);

/* ============================================================================
 * 2. Built-in HTTP / REST Client (.http)
 * ============================================================================ */

typedef struct {
    char method[16];
    char url[256];
    char body[512];
} DitHttpReq;

/**
 * Parses a .http request line (GET/POST/PUT/DELETE/PATCH <url>), skips comment
 * lines (# or //), captures the optional body after a blank line, and
 * substitutes {{KEY}} variables using env_kv ("KEY=VAL\n...").
 * Returns 0 on success, -1 on error.
 */
int32_t dit_http_parse(const char *http_doc,
                          const char *env_kv,
                          DitHttpReq *out_req);

/**
 * Formats a shell-safe curl command:
 *   curl -sS -X <METHOD> "<URL>"
 * plus `-H "Content-Type: application/json" -d '...'` when body is non-empty.
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_http_format_curl(const DitHttpReq *req,
                                char *out,
                                int32_t out_cap);

/* ============================================================================
 * 3. Test Runner GUI + Code Coverage
 * ============================================================================ */

typedef struct {
    int32_t total;
    int32_t passed;
    int32_t failed;
    int32_t covered_lines;
    int32_t total_lines;
} DitTestSummary;

/**
 * Records coverage state for a 1-based line number.
 * Sets cov_map[line - 1] to 2 (covered) if hit != 0, otherwise sets it to 1
 * (uncovered) if it was previously 0.
 */
void dit_cov_record(uint8_t *cov_map,
                       int32_t max_lines,
                       int32_t line,
                       int32_t hit);

/**
 * Returns integer coverage percentage (0..100) of lines with value 2 out of
 * tracked lines (value 1 or 2), or 0 if no lines are tracked.
 */
int32_t dit_cov_percent(const uint8_t *cov_map, int32_t total_lines);

/**
 * Aggregates test results (res != 0 is passed, res == 0 is failed).
 * When rerun_failed_only is non-zero, only failed entries are counted in
 * out->total.
 * Returns out->failed, or -1 on invalid arguments.
 */
int32_t dit_test_run_summary(const int32_t *results,
                                int32_t count,
                                int32_t rerun_failed_only,
                                DitTestSummary *out);

#ifdef __cplusplus
}
#endif

#endif /* DIT_TOOLS_H */
