# DitEditor Specification v0.1.0-alpha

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
| `src/render.dt` | `f90..f97` | Pure-Dit ANSI terminal renderer |

## Effects Policy

- Core engine modules (`buffer`, `lines`, `cursor`, `undo`, `syntax`, `search`, `theme`, `command`) are **pure** (no `@i`, `@f`, `@t`, `@n` effects).
- Only `render.dt`, `examples/demo.dt`, and `tests/core_test.dt` use `@i` for terminal I/O.
