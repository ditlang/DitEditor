#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "platform_tui.h"

#include <stdlib.h>

#if defined(_WIN32)
#include <io.h>
#include <stdio.h>
#else
#include <unistd.h>
#endif

int dit_tui_is_tty(void) {
#if defined(_WIN32)
    return _isatty(_fileno(stdin)) != 0 ? 1 : 0;
#else
    return isatty(STDIN_FILENO) != 0 ? 1 : 0;
#endif
}

int dit_tui_supports_ansi(void) {
#if defined(_WIN32)
    const char *wt = getenv("WT_SESSION");
    if (wt && wt[0] != '\0') {
        return 1;
    }
    const char *ansicon = getenv("ANSICON");
    if (ansicon && ansicon[0] != '\0') {
        return 1;
    }
    const char *term = getenv("TERM");
    if (term && term[0] != '\0') {
        return 1;
    }
    return 0;
#else
    return 1;
#endif
}
