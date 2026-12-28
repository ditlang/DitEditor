# DitEditor Specification v0.2.0-alpha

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

## Effects Policy

- Core engine modules (`buffer`, `lines`, `cursor`, `undo`, `syntax`, `search`, `theme`, `command`, `tabs`, `layout`, `diag`, `palette`) are **pure** (no `@i`, `@f`, `@t`, `@n` effects).
- Only `input.dt` (`f134..f135`), `fs.dt`, `render.dt`, `examples/demo.dt`, `examples/interactive.dt`, and `tests/core_test.dt` use `@i` for terminal I/O.
