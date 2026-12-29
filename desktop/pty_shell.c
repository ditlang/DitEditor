#if !defined(_WIN32)
#if !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#if !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE 1
#endif
#endif

#include "pty_shell.h"

#include <stdio.h>

#if defined(_WIN32)
#define DIT_POPEN _popen
#define DIT_PCLOSE _pclose
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <util.h>
#else
#include <pty.h>
#endif
#define DIT_POPEN popen
#define DIT_PCLOSE pclose
#endif

int dit_pty_has_posix_pty(void) {
#if defined(_WIN32)
    return 0;
#else
    return 1;
#endif
}

int dit_pty_run_capture(const char *cmd, char *out, int out_cap) {
    if (!cmd || cmd[0] == '\0') {
        return -1;
    }
    if (out && out_cap <= 0) {
        return -1;
    }
    if (out) {
        out[0] = '\0';
    }

    FILE *fp = DIT_POPEN(cmd, "r");
    if (!fp) {
        return -1;
    }

    size_t total = 0;
    size_t limit = (out && out_cap > 1) ? (size_t)(out_cap - 1) : 0;
    while (total < limit) {
        size_t n = fread(out + total, 1, limit - total, fp);
        if (n == 0) {
            break;
        }
        total += n;
    }
    if (out) {
        out[total] = '\0';
    }

    /* Drain any remaining output so the child exits cleanly. */
    char discard[256];
    while (!feof(fp) && !ferror(fp)) {
        if (fread(discard, 1, sizeof(discard), fp) == 0) {
            break;
        }
    }

    int status = DIT_PCLOSE(fp);
    if (status == -1) {
        return -1;
    }

#if defined(_WIN32)
    return status;
#else
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}

#if defined(_WIN32)

int dit_pty_open(DitPtySession *sess, const char *shell_path) {
    (void)sess;
    (void)shell_path;
    return -1;
}

int dit_pty_write(DitPtySession *sess, const char *data, int len) {
    (void)sess;
    (void)data;
    (void)len;
    return -1;
}

int dit_pty_read(DitPtySession *sess, char *out, int out_cap) {
    (void)sess;
    if (out && out_cap > 0) {
        out[0] = '\0';
    }
    return -1;
}

int dit_pty_close(DitPtySession *sess) {
    (void)sess;
    return -1;
}

#else

int dit_pty_open(DitPtySession *sess, const char *shell_path) {
    if (!sess) {
        return -1;
    }

    sess->master_fd = -1;
    sess->pid = -1;
    sess->active = 0;

    const char *shell = (shell_path && shell_path[0] != '\0') ? shell_path : "/bin/sh";
    int master_fd = -1;
    int slave_fd = -1;

    if (openpty(&master_fd, &slave_fd, NULL, NULL, NULL) == -1) {
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(master_fd);
        close(slave_fd);
        return -1;
    }

    if (pid == 0) {
        close(master_fd);

        if (setsid() == -1) {
            _exit(127);
        }
        if (ioctl(slave_fd, TIOCSCTTY, 0) == -1) {
            _exit(127);
        }
        if (dup2(slave_fd, STDIN_FILENO) == -1 ||
            dup2(slave_fd, STDOUT_FILENO) == -1 ||
            dup2(slave_fd, STDERR_FILENO) == -1) {
            _exit(127);
        }
        if (slave_fd > STDERR_FILENO) {
            close(slave_fd);
        }

        char *argv[2];
        argv[0] = (char *)shell;
        argv[1] = NULL;
        execvp(shell, argv);
        _exit(127);
    }

    close(slave_fd);

    int flags = fcntl(master_fd, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(master_fd, F_SETFL, flags | O_NONBLOCK);
    }

    sess->master_fd = master_fd;
    sess->pid = (int)pid;
    sess->active = 1;
    return 0;
}

int dit_pty_write(DitPtySession *sess, const char *data, int len) {
    if (!sess || !sess->active || sess->master_fd < 0 || !data || len < 0) {
        return -1;
    }
    if (len == 0) {
        return 0;
    }

    int total = 0;
    while (total < len) {
        ssize_t n = write(sess->master_fd, data + total, (size_t)(len - total));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return total;
            }
            return -1;
        }
        if (n == 0) {
            break;
        }
        total += (int)n;
    }
    return total;
}

int dit_pty_read(DitPtySession *sess, char *out, int out_cap) {
    if (!sess || !sess->active || sess->master_fd < 0 || !out || out_cap <= 0) {
        return -1;
    }
    out[0] = '\0';

    if (out_cap == 1) {
        return 0;
    }

    ssize_t n;
    do {
        n = read(sess->master_fd, out, (size_t)(out_cap - 1));
    } while (n < 0 && errno == EINTR);

    if (n > 0) {
        out[n] = '\0';
        return (int)n;
    }
    if (n == 0 || errno == EAGAIN || errno == EWOULDBLOCK || errno == EIO) {
        return 0;
    }
    return -1;
}

int dit_pty_close(DitPtySession *sess) {
    if (!sess) {
        return -1;
    }

    if (sess->master_fd >= 0) {
        close(sess->master_fd);
        sess->master_fd = -1;
    }

    int rc = 0;
    if (sess->pid > 0) {
        int status = 0;
        pid_t w;
        do {
            w = waitpid((pid_t)sess->pid, &status, 0);
        } while (w < 0 && errno == EINTR);
        if (w < 0 && errno != ECHILD) {
            rc = -1;
        }
        sess->pid = -1;
    }

    sess->active = 0;
    return rc;
}

#endif /* _WIN32 */
