#ifndef DIT_LSP_CLIENT_H
#define DIT_LSP_CLIENT_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Formats an LSP/DAP JSON-RPC payload with a Content-Length header:
 *   "Content-Length: <len>\r\n\r\n<json>"
 *
 * The output buffer is always NUL-terminated on success.
 * Returns the number of bytes written (excluding the trailing NUL),
 * or -1 if arguments are invalid or out_cap is too small.
 */
int dit_lsp_format_frame(const char *json, char *out, int out_cap);

/**
 * Parses a "Content-Length: N" header (case-insensitive header key).
 * Accepts either a single header line or a multi-line header block.
 * Returns the non-negative length N, or -1 if missing or invalid.
 */
int dit_lsp_parse_content_length(const char *header);

/**
 * Handle to a spawned LSP/DAP subprocess communicating over stdio pipes.
 */
typedef struct DitLspProc {
    int in_fd;
    int out_fd;
    int pid;
    int active;
} DitLspProc;

/**
 * Spawns an LSP/DAP subprocess with stdin/stdout connected to pipes.
 * On POSIX uses pipe + fork + dup2 + execvp and sets proc->active = 1.
 * Returns 0 on success, or -1 on error (or on Windows stubs).
 */
int dit_lsp_spawn(DitLspProc *proc, const char *cmd, char *const argv[]);

/**
 * Formats json as an LSP Content-Length frame and writes it completely to proc.
 * Returns the number of bytes written, or -1 on error.
 */
int dit_lsp_write_frame(DitLspProc *proc, const char *json);

/**
 * Reads a single LSP Content-Length framed message from proc into out.
 * Reads headers until "\r\n\r\n", parses Content-Length, reads the body
 * bounded by out_cap - 1 (draining any excess), and NUL-terminates out.
 * Returns the number of body bytes stored in out, or -1 on error/EOF.
 */
int dit_lsp_read_frame(DitLspProc *proc, char *out, int out_cap);

/**
 * Closes subprocess stdio fds, reaps the child with waitpid, and resets active = 0.
 * Returns 0 on success, or -1 on error.
 */
int dit_lsp_close(DitLspProc *proc);

#ifdef __cplusplus
}
#endif

#endif /* DIT_LSP_CLIENT_H */
