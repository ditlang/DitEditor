#ifndef DIT_RUNTIME_BRIDGE_H
#define DIT_RUNTIME_BRIDGE_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Maps a source file path's extension to the standard LSP server command name:
 *   .c, .h, .cpp, .hpp, .m, .mm   -> "clangd"
 *   .py                           -> "pyright-langserver"
 *   .rs                           -> "rust-analyzer"
 *   .ts, .tsx, .js, .jsx          -> "typescript-language-server"
 *   .go                           -> "gopls"
 *   .dt                           -> "dit-lsp"
 *
 * Returns a static command string, or NULL if unknown or path is NULL.
 */
const char *dit_rt_detect_lang_server(const char *path);

/**
 * Maps a source file path's extension to the standard formatter command name:
 *   .c, .h, .cpp, .m, .mm         -> "clang-format"
 *   .py                           -> "ruff"
 *   .rs                           -> "rustfmt"
 *   .ts, .tsx, .js, .jsx          -> "prettier"
 *   .go                           -> "gofmt"
 *
 * Returns a static command string, or NULL if unknown or path is NULL.
 */
const char *dit_rt_detect_formatter(const char *path);

/**
 * Formats a JSON-RPC 2.0 LSP `initialize` request payload for the given root URI.
 * If root_uri is NULL or empty, emits `"rootUri":null`.
 *
 * The output buffer is always NUL-terminated on success.
 * Returns the number of bytes written (excluding the trailing NUL),
 * or -1 if arguments are invalid or out_cap is too small.
 */
int dit_rt_lsp_init_payload(const char *root_uri, char *out, int out_cap);

/**
 * Formats a JSON payload for local Ollama `/api/generate`:
 *   {"model":"...","prompt":"...","stream":false}
 * with JSON escaping for quotes, backslashes, and control characters.
 *
 * The output buffer is always NUL-terminated on success.
 * Returns the number of bytes written (excluding the trailing NUL),
 * or -1 if arguments are invalid or out_cap is too small.
 */
int dit_rt_ai_ollama_payload(const char *model, const char *prompt, char *out, int out_cap);

/**
 * Converts line endings in `src` cleanly between LF (to_crlf == 0) and
 * CRLF (to_crlf != 0) without doubling existing CRLF sequences (\r\r\n).
 * Standalone '\r' characters are also normalized to the target line ending.
 *
 * The output buffer is always NUL-terminated on success.
 * Returns the number of bytes written (excluding the trailing NUL),
 * or -1 if arguments are invalid or out_cap is too small.
 */
int dit_rt_convert_eol(const char *src, int to_crlf, char *out, int out_cap);

/**
 * Reads `<repo_dir>/.git/HEAD` directly to extract the active branch name
 * (handling `ref: refs/heads/<name>` and detached HEAD short hash).
 *
 * The output buffer is always NUL-terminated on success.
 * Returns 0 on success, or -1 on error.
 */
int dit_rt_git_branch(const char *repo_dir, char *out, int out_cap);

#ifdef __cplusplus
}
#endif

#endif /* DIT_RUNTIME_BRIDGE_H */
