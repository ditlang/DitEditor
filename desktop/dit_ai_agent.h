#ifndef DIT_AI_AGENT_H
#define DIT_AI_AGENT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. Codebase Indexing / Semantic RAG (@codebase)
 * ============================================================================ */

#define DIT_RAG_MAX_DOCS 32

typedef struct {
    char path[96];
    char content[512];
    int32_t active;
} DitRagDoc;

typedef struct {
    DitRagDoc docs[DIT_RAG_MAX_DOCS];
    int32_t count;
} DitRagIndex;

/**
 * Initializes (clears) a RAG index structure.
 */
void dit_rag_init(DitRagIndex *idx);

/**
 * Adds a document to the RAG index.
 * Returns the assigned document index (0..DIT_RAG_MAX_DOCS-1), or -1 if full
 * or arguments are invalid.
 */
int32_t dit_rag_add_doc(DitRagIndex *idx, const char *path, const char *content);

/**
 * Scores indexed documents by case-insensitive token overlap with query,
 * giving extra weight when query tokens match doc->path. Sorts descending
 * and writes up to max_results matching doc indices into out_indices.
 * Returns the number of matching document indices written.
 */
int32_t dit_rag_query(const DitRagIndex *idx,
                      const char *query,
                      int32_t *out_indices,
                      int32_t max_results);

/* ============================================================================
 * 2. Multi-File Agent / Composer
 * ============================================================================ */

#define DIT_COMPOSER_MAX_STEPS 16

typedef struct {
    char file[64];
    char action[64];
    int32_t status; /* 0=pending, 1=applied, 2=verified, 3=failed */
} DitComposerStep;

typedef struct {
    DitComposerStep steps[DIT_COMPOSER_MAX_STEPS];
    int32_t count;
    int32_t tests_passed;
} DitComposerPlan;

/**
 * Initializes (clears) a composer plan.
 */
void dit_composer_init(DitComposerPlan *plan);

/**
 * Appends a new pending step to the composer plan.
 * Returns the step index (0..DIT_COMPOSER_MAX_STEPS-1), or -1 if full or
 * arguments are invalid.
 */
int32_t dit_composer_add_step(DitComposerPlan *plan,
                              const char *file,
                              const char *action);

/**
 * Updates the status of an existing step (0=pending, 1=applied, 2=verified,
 * 3=failed).
 * Returns 0 on success, or -1 if invalid index or status.
 */
int32_t dit_composer_mark_step(DitComposerPlan *plan,
                               int32_t idx,
                               int32_t status);

/**
 * Formats a clean multi-line review summary showing [PEND]/[DONE]/[PASS]/[FAIL],
 * file, action, and overall counts into out.
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error
 * or buffer overflow.
 */
int32_t dit_composer_summary(const DitComposerPlan *plan,
                             char *out,
                             int32_t out_cap);

/* ============================================================================
 * 3. MCP Tool Loop (JSON-RPC 2.0)
 * ============================================================================ */

/**
 * Formats: {"jsonrpc":"2.0","id":<id>,"method":"tools/list","params":{}}
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_mcp_tools_list_req(int32_t id, char *out, int32_t out_cap);

/**
 * Formats:
 * {"jsonrpc":"2.0","id":<id>,"method":"tools/call","params":{"name":"<tool>","arguments":<args_json>}}
 * Defaults arguments to {} if args_json is NULL or empty. JSON-escapes tool_name.
 * Returns the number of bytes written (excluding trailing NUL), or -1 on error.
 */
int32_t dit_mcp_tools_call_req(int32_t id,
                               const char *tool_name,
                               const char *args_json,
                               char *out,
                               int32_t out_cap);

/**
 * Dispatches safe built-in MCP tools:
 *   "echo"      -> copies arg
 *   "version"   -> "DitEditor MCP 0.4.0"
 *   "list_caps" -> "echo,version,list_caps"
 * Returns the number of bytes written (excluding trailing NUL), or -1 if
 * unknown tool or error.
 */
int32_t dit_mcp_dispatch_builtin(const char *tool_name,
                                 const char *arg,
                                 char *out,
                                 int32_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* DIT_AI_AGENT_H */
