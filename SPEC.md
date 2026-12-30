# DitEditor Specification v0.4.0-alpha

DitEditor is a modular, deterministic code editor written purely in [Dit](https://github.com/ditlang/Dit).

## Module Function ID Ranges

| Module | IDs | Responsibility |
| --- | --- | --- |
| `src/buffer.dt` | `f10..f19` | Gap buffer storage & O(1) edits |
| `src/lines.dt` | `f20..f27` | Line index, row/col, navigation |
| `src/cursor.dt` | `f30..f39` | Selection ranges & viewport scrolling |
| `src/undo.dt` | `f40..f47` | Undo/redo operation stack |
| `src/syntax.dt` | `f50..f59` | ASCII token classifier & Dark+ colors |
| `src/search.dt` | `f60..f67` | Char search, word bounds, bracket match |
| `src/theme.dt` | `f70..f77` | Dark+ / Light+ RGB color tokens |
| `src/command.dt` | `f80..f87` | Editor state & command palette dispatcher |
| `src/render.dt` | `f90..f99` | Pure-Dit ANSI renderer (tabs, sidebar, palette, status) |
| `src/tabs.dt` | `f100..f108` | Multi-tab buffer manager |
| `src/layout.dt` | `f110..f117` | Split-pane geometry & scrollbar math |
| `src/diag.dt` | `f120..f125` | Diagnostics & bracket balance checker |
| `src/input.dt` | `f130..f135` | Keyboard & VT100/ANSI escape decoder |
| `src/palette.dt` | `f140..f147` | Command palette state & dispatch |
| `src/fs.dt` | `f148..f149` | Buffer ↔ stdout/stdin streaming helpers |
| `src/emmet.dt` | `f150..f154` | Emmet abbreviation tokenizer & linked-editing tag matcher |
| `src/debug.dt` | `f155..f162` | Debugger state (breakpoints, logpoints, hit counts, stepping) |
| `src/tasks.dt` | `f163..f167` | Task runner & problem matcher counters |
| `src/merge.dt` | `f168..f172` | 3-way merge conflict marker detector & resolver |
| `src/notebook.dt` | `f173..f177` | Interactive notebook (`.ipynb`) cell state machine |
| `src/ai.dt` | `f178..f182` | AI inline ghost-text suggestion & chat/agent state |
| `src/remote.dt` | `f183..f186` | Remote workspace mode (local/SSH/DevContainer/Tunnel) & trust |
| `src/kanban.dt` | `f187..f189` | Kanban board state machine (TODO / IN PROGRESS / DONE) |
| `src/fold.dt` | `f190..f193` | Per-line code folding state |
| `src/brackets.dt` | `f194..f196` | Bracket pair colorization (gold/orchid/blue) |
| `src/utf8.dt` | `f210..f214` | UTF-8 lead/continuation byte helpers, EOL toggle, wide-char hint |
| `src/session.dt` | `f215..f218` | Session persistence & hot-exit state |
| `src/watcher.dt` | `f219..f222` | File watcher mtime/size change detector & reload counter |
| `src/search_ext.dt` | `f223..f226` | Fuzzy char match, path separator, skip & scoring helpers |
| `src/lsp.dt` | `f227..f230` | LSP client lifecycle, request sequence & diagnostic count |
| `src/dap.dt` | `f231..f234` | DAP debugger state, frame depth, watch count & eval seq |
| `src/pty.dt` | `f235..f238` | PTY shell integration (exit code, alt screen, tabs) |
| `src/collab.dt` | `f239..f242` | Live-share collaboration session & revision tracker |
| `src/a11y.dt` | `f243..f246` | Accessibility flags, i18n locale (`en`/`id`/`ja`), focus cycling |
| `src/test_runner.dt` | `f197..f199` | Test runner pass/fail aggregator |
| `src/composer.dt` | `f203..f206` | Multi-file AI Composer plan state |
| `src/checkpoint.dt` | `f207..f209` | Checkpoint ring snapshot metadata |
| `src/coverage.dt` | `f247..f250` | Line coverage tracker & percentage |
| `src/profiler.dt` | `f251..f255` | CPU flamegraph & memory allocation tracker |

## Effects Policy

- All engine modules exported by `src/engine.dt` (including `f150..f196` and `f210..f246`) are **pure** (no `@i`, `@f`, `@t`, `@n` effects).
- Shared cross-platform C-ABI declarations live in `src/dit_engine.h`; portable C99 helpers live in `desktop/lsp_client.{h,c}`, `desktop/pty_shell.{h,c}`, and `desktop/platform_tui.{h,c}`.
- Only `input.dt` (`f134..f135`), `fs.dt`, `render.dt`, `examples/demo.dt`, `examples/interactive.dt`, and `tests/core_test.dt` use `@i` for terminal I/O.
