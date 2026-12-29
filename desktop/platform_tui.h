#ifndef DIT_PLATFORM_TUI_H
#define DIT_PLATFORM_TUI_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Returns 1 if stdin is attached to an interactive terminal (TTY), else 0.
 */
int dit_tui_is_tty(void);

/**
 * Returns 1 on Linux/macOS or when WT_SESSION, ANSICON, or TERM is set, else 0.
 */
int dit_tui_supports_ansi(void);

#ifdef __cplusplus
}
#endif

#endif /* DIT_PLATFORM_TUI_H */
