#ifndef DIT_PTY_SHELL_H
#define DIT_PTY_SHELL_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Returns 1 on POSIX platforms (Linux/macOS), 0 on Windows.
 */
int dit_pty_has_posix_pty(void);

/**
 * Runs cmd via popen/_popen and performs a safe, bounded read into out.
 * If out is non-NULL and out_cap > 0, out is always NUL-terminated.
 * Returns the command exit code, or -1 on error.
 */
int dit_pty_run_capture(const char *cmd, char *out, int out_cap);

/**
 * Handle to an interactive PTY shell session.
 */
typedef struct DitPtySession {
    int master_fd;
    int pid;
    int active;
} DitPtySession;

/**
 * Opens an interactive PTY session running shell_path (defaults to "/bin/sh" if NULL).
 * On POSIX uses openpty + fork + setsid + TIOCSCTTY and sets master_fd non-blocking.
 * Returns 0 on success, or -1 on error (or on Windows stubs).
 */
int dit_pty_open(DitPtySession *sess, const char *shell_path);

/**
 * Writes up to len bytes from data to the PTY session master fd.
 * Returns the number of bytes written, or -1 on error.
 */
int dit_pty_write(DitPtySession *sess, const char *data, int len);

/**
 * Performs a non-blocking read of available bytes from the PTY session into out.
 * If out_cap > 0, out is always NUL-terminated.
 * Returns the number of bytes read (0 if no data available or EOF), or -1 on error.
 */
int dit_pty_read(DitPtySession *sess, char *out, int out_cap);

/**
 * Closes the PTY master fd, reaps the child process, and resets active = 0.
 * Returns 0 on success, or -1 on error.
 */
int dit_pty_close(DitPtySession *sess);

#ifdef __cplusplus
}
#endif

#endif /* DIT_PTY_SHELL_H */
