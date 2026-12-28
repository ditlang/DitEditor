# DitEditor

An ultra-compact, deterministic code editor — designed as a lightweight alternative to **Visual Studio Code** — written **purely in [Dit](https://github.com/ditlang/Dit)**.

Instead of shipping Electron, Chromium, Node.js, and hundreds of megabytes of JavaScript, **DitEditor** compiles its gap buffer, line index, selection/viewport state, undo/redo stack, syntax lexer, search/bracket matcher, command dispatcher, theme tokens, and ANSI terminal renderer straight into a standalone native binary (**~17–36 KB**) with zero C, zero ncurses, and zero external runtime dependencies.

## Architecture

- **`src/buffer.dt`** (`f10..f19`): Heap-backed gap buffer (`buf_new`, `buf_cap`, `buf_gap_start`, `buf_gap_end`, `buf_len`, `buf_insert_char`, `buf_delete_char`, `buf_move_left`, `buf_move_right`, `buf_char_at`).
- **`src/lines.dt`** (`f20..f27`): Line index & navigation (`line_count`, `line_start`, `line_end`, `line_len`, `cursor_line`, `cursor_col`, `buf_move_to`, `line_is_empty`).
- **`src/cursor.dt`** (`f30..f39`): VS Code-style selection ranges and viewport scrolling (`sel_new`, `sel_set`, `sel_clear`, `sel_has`, `sel_start`, `sel_end`, `sel_len`, `vp_new`, `vp_scroll_to`, `vp_is_visible`).
- **`src/undo.dt`** (`f40..f47`): Deterministic undo/redo operation stack (`hist_new`, `hist_count`, `hist_cursor`, `hist_can_undo`, `hist_can_redo`, `hist_push`, `hist_undo`, `hist_redo`).
- **`src/syntax.dt`** (`f50..f59`): ASCII lexer / token classifier (`whitespace`, `ident`, `number`, `string`, `comment`, `operator`, `delimiter`) mapped to Dark+ RGB colors.
- **`src/search.dt`** (`f60..f67`): Forward/backward char search, occurrence counting, word boundaries, and nested bracket matching (`()`, `[]`, `{}`).
- **`src/theme.dt`** (`f70..f77`): Semantic **Dark+** and **Light+** color tokens (`0x00RRGGBB`).
- **`src/command.dt`** (`f80..f87`): Editor state & command palette dispatcher (insert, backspace, arrows, undo, redo, save, toggle theme, toggle sidebar, Home/End).
- **`src/render.dt`** (`f90..f97`): Pure-Dit ANSI terminal renderer with line-number gutter, cursor highlight, syntax coloring, tab bar, and VS Code-style status bar.

## DitEditor vs Visual Studio Code

| | Visual Studio Code | DitEditor |
| --- | --- | --- |
| Authoring language | TypeScript / JS | Pure [Dit](https://github.com/ditlang/Dit) (`.dt`) |
| Runtime | Electron (Chromium + Node.js) | None — standalone native binary (**~17–36 KB**) |
| Terminal/UI deps | DOM / Canvas / CSS | Pure-Dit ANSI renderer (`w`/`P`, zero C/ncurses) |
| Type & effect checking | TypeScript | Built-in `dit check` (`@i` effect enforcement) |
| Current status | Production | Early alpha (core editor engine + ANSI demo) |

## Quickstart

Requires the [Dit](https://github.com/ditlang/Dit) compiler (`dit` on `PATH`, at `../Dit/dit`, or via `DIT=/path/to/dit`).

```sh
./diteditor list         # List core modules and examples
./diteditor check        # Type & effect check all 11 .dt files
./diteditor test         # Run 68/68 deterministic assertions
./diteditor run          # Run the standalone ANSI editor demo
./diteditor build        # Compile standalone native binary to build/diteditor
./diteditor bench        # Print binary size and render timing
```

## Roadmap

- [x] Gap buffer, line index, selection, viewport, undo/redo, syntax lexer, search, bracket matching, Dark+/Light+ themes, command dispatcher, and ANSI renderer in pure Dit
- [x] Standalone demo (`examples/demo.dt`) rendering syntax-highlighted buffer with gutter and status bar
- [x] 68/68 deterministic unit assertions (`tests/core_test.dt`)
- [ ] Interactive raw-mode keyboard event loop (VT100 key decoding via `q`)
- [ ] File open / save directly via Dit `@f` effects
- [ ] Multi-tab buffer manager & split pane layout
- [ ] Native GUI host bridge via [DitNative](https://github.com/ditlang/DitNative) & `dit llvm --lib`

## License

MIT — see [LICENSE](LICENSE).
