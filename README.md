# DitEditor

An ultra-compact, deterministic code editor — designed as a lightweight alternative to **Visual Studio Code** — written **purely in [Dit](https://github.com/ditlang/Dit)**.

Instead of shipping Electron, Chromium, Node.js, and hundreds of megabytes of JavaScript, **DitEditor** compiles its gap buffer, line index, selection/viewport state, undo/redo stack, syntax lexer, search/bracket matcher, multi-tab manager, split-pane layout, bracket diagnostics, VT100 keyboard decoder, command palette, file I/O helpers, theme tokens, ANSI renderer, and **pure-Dit VS Code desktop window rasterizer** straight into a standalone native binary (**~36–37 KB**) with zero C, zero ncurses, and zero external runtime dependencies.

## Ecosystem Architecture

```text
ditlang/Dit          → Compiler & language (ARM64 bootstrap, LLVM IR, C-ABI --lib)
ditlang/DitNative    → Cross-platform UI framework (React Native / Flutter alternative)
ditlang/DitDesktop   → Desktop windowing & OS shell (window, vector icons, dialogs, clipboard)
ditlang/DitEditor    → VS Code alternative built on Dit + DitDesktop
```

## Rendered Pure-Dit Desktop Window (960×560)

Every pixel below was rendered directly by a standalone pure-Dit binary (`./diteditor desktop`, scanline streaming with `< 1 KB` RAM):

![DitEditor Desktop Window](docs/desktop.png)

## Features & Modules (`src/`)

- **`src/buffer.dt`** (`f10..f19`): Heap-backed gap buffer (`buf_new`, `buf_cap`, `buf_gap_start`, `buf_gap_end`, `buf_len`, `buf_insert_char`, `buf_delete_char`, `buf_move_left`, `buf_move_right`, `buf_char_at`).
- **`src/lines.dt`** (`f20..f27`): Line index & navigation (`line_count`, `line_start`, `line_end`, `line_len`, `cursor_line`, `cursor_col`, `buf_move_to`, `line_is_empty`).
- **`src/cursor.dt`** (`f30..f39`): VS Code-style selection ranges and viewport scrolling (`sel_new`, `sel_set`, `sel_clear`, `sel_has`, `sel_start`, `sel_end`, `sel_len`, `vp_new`, `vp_scroll_to`, `vp_is_visible`).
- **`src/undo.dt`** (`f40..f47`): Deterministic undo/redo operation stack (`hist_new`, `hist_count`, `hist_cursor`, `hist_can_undo`, `hist_can_redo`, `hist_push`, `hist_undo`, `hist_redo`).
- **`src/syntax.dt`** (`f50..f59`): ASCII lexer / token classifier (`whitespace`, `ident`, `number`, `string`, `comment`, `operator`, `delimiter`) mapped to Dark+ RGB colors.
- **`src/search.dt`** (`f60..f67`): Forward/backward char search, occurrence counting, word boundaries, and nested bracket matching (`()`, `[]`, `{}`).
- **`src/theme.dt`** (`f70..f77`): Semantic **Dark+** and **Light+** color tokens (`0x00RRGGBB`).
- **`src/command.dt`** (`f80..f87`): Editor state & command palette dispatcher (insert, backspace, arrows, undo, redo, save, toggle theme, toggle sidebar, Home/End).
- **`src/tabs.dt`** (`f100..f108`): Multi-tab buffer manager (`tabs_new`, `tabs_count`, `tabs_active_idx`, `tabs_open`, `tabs_get`, `tabs_active`, `tabs_switch`, `tabs_next`, `tabs_close`).
- **`src/layout.dt`** (`f110..f117`): Split-pane geometry (`single`, `vsplit`, `hsplit`), sidebar width calculation, and scrollbar thumb positioning.
- **`src/diag.dt`** (`f120..f125`): Code diagnostics & bracket balance checker (`()`, `[]`, `{}`).
- **`src/input.dt`** (`f130..f135`): Keyboard & VT100/ANSI escape decoder (`Ctrl+S` save, `Ctrl+Z` undo, `Ctrl+Y` redo, `Ctrl+B` sidebar, `Ctrl+L` theme, `Ctrl+A/E` Home/End, `Ctrl+Q` quit, `ESC [ C/D/H/F` arrows/Home/End).
- **`src/palette.dt`** (`f140..f147`): Command palette state, up/down wrap navigation, and action dispatch.
- **`src/fs.dt`** (`f148..f149`): Buffer ↔ stdout/stdin streaming helpers.
- **`src/render.dt`** (`f90..f99`): Pure-Dit ANSI terminal renderer with multi-tab bar, sidebar explorer panel, command palette overlay, syntax-highlighted lines, cursor, diagnostics count, and VS Code-style status bar.
- **`src/utf8.dt`, `src/session.dt`, `src/watcher.dt`, `src/search_ext.dt`, `src/lsp.dt`, `src/dap.dt`, `src/pty.dt`, `src/collab.dt`, `src/a11y.dt`** (`f210..f246`): Pure-Dit core modules for UTF-8/CRLF/Unicode classification, session state, file watcher polling, extended search/filtering, LSP/DAP/PTY state machines, collaborative edit tracking, and accessibility navigation.
- **Cross-platform C99 helpers (`desktop/`)**: `lsp_client`, `pty_shell`, and `platform_tui` paired with the cross-platform CLI (`desktop/cli_main.c`), built and verified by the GitHub Actions CI matrix across **Linux, macOS, and Windows** (`.github/workflows/ci.yml`).

## DitEditor vs Visual Studio Code

| | Visual Studio Code | DitEditor |
| --- | --- | --- |
| Authoring language | TypeScript / JS | Pure [Dit](https://github.com/ditlang/Dit) (`.dt`) |
| Runtime | Electron (Chromium + Node.js) | None — standalone native binary (**~59 KB** CLI) |
| Terminal/UI deps | DOM / Canvas / CSS | Pure-Dit ANSI renderer (`w`/`P`, zero C/ncurses) |
| Type & effect checking | TypeScript | Built-in `dit check` (`@i` effect enforcement) |
| Current status | Production | Early alpha (32 core modules in `src/`, cross-platform CLI + C99 helpers `lsp_client`, `pty_shell`, `platform_tui`, macOS AppKit host, CI matrix for Linux/macOS/Windows) |

## Benchmark (Storage, RAM & Startup)

Measured on Linux `x86_64` (`ditc` + `clang -O2`) for the current pure-Dit engine (`src/engine.dt`, 32 core modules in `src/`) vs. typical desktop Visual Studio Code figures:

| Metric | DitEditor (`linux x86_64` measured) | DitEditor (`DitEditor.app` macOS) | Visual Studio Code (typical) |
| --- | --- | --- | --- |
| Engine object (`build/dit_engine.o`) | **73 KB** (`74,096 B`) — `text` 32.0 KB (`32,726 B`), `data` 0 B, `bss` 16 B | Bundled in `.app` | Bundled in Electron/JS |
| Executable size | `diteditor-cli`: **59 KB** (`60,304 B`) · `core_test`: **70 KB** (`71,632 B`) | **~257 KB** | Installer **~100–120 MB**; installed **~300–500 MB** |
| Source footprint | `src/`: **164 KB** · `desktop/`: **232 KB** | — | Multi-GB with deps/extensions |
| Static RAM (`data + bss`) | **736 B** (`diteditor-cli`) / **16 B** (`dit_engine.o`) | AppKit + Dit arena | **~300–600 MB** idle (**1–2+ GB** active) |
| Startup + self-test (cold) | **2.81 ms** (`diteditor-cli`) · **2.51 ms** (`core_test`) | Instant (native binary) | **~1–3 s** |

> **Note:** `diteditor-cli` is a headless engine + CLI self-test binary without Chromium, a GPU compositor, marketplace extensions, or active LSP daemons, so numbers reflect the raw pure-Dit engine footprint rather than a full multi-process IDE.

Reproduce locally:

```sh
./diteditor engine && ./diteditor cli && ./diteditor test
ls -la build/dit_engine.o build/diteditor-cli build/core_test
size build/dit_engine.o build/diteditor-cli build/core_test
```

## Quickstart

Requires the [Dit](https://github.com/ditlang/Dit) compiler (`dit` on `PATH`, at `../Dit/dit`, or via `DIT=/path/to/dit`).

```sh
./diteditor list                   # List core modules and examples
./diteditor check                  # Type & effect check all .dt files
./diteditor test                   # Run 208/208 deterministic assertions
./diteditor app                    # Build & launch native macOS DitEditor.app (126 KB, pure-Dit engine)
./diteditor run                    # Run the full-feature ANSI editor demo
./diteditor desktop                # Render 960x560 VS Code desktop window (PPM/PNG; OPEN=1 to launch on macOS)
./diteditor interactive            # Run stdin-driven interactive editing session
./diteditor build demo             # Compile demo to build/diteditor
./diteditor build interactive      # Compile interactive binary
./diteditor bench                  # Print binary sizes and render timing
```

### Pipe Keystrokes Into Interactive Mode

```sh
printf 'f0 >v@i P"Hello"\n# DitEditor!\x13\x11' | ./build/diteditor-interactive
```

Shortcuts: `Ctrl+S` Save · `Ctrl+Z` Undo · `Ctrl+Y` Redo · `Ctrl+B` Sidebar · `Ctrl+L` Theme · `Ctrl+A`/`Ctrl+E` Home/End · `ESC [ C/D/H/F` Arrows/Home/End · `Ctrl+Q` Quit.

## Roadmap

- [x] Gap buffer, line index, selection, viewport, undo/redo, syntax lexer, search, bracket matching, Dark+/Light+ themes, command dispatcher, and ANSI renderer in pure Dit
- [x] Multi-tab manager (`src/tabs.dt`), split-pane layout (`src/layout.dt`), bracket diagnostics (`src/diag.dt`), command palette (`src/palette.dt`), and I/O helpers (`src/fs.dt`)
- [x] Native macOS **`DitEditor.app`** (**257 KB**, crisp `NSBezierPath` vector icons, hover states, full menu bar) linked to pure-Dit `build/dit_engine.o` (`108` C-ABI functions): **IntelliSense (`Ctrl+Space`)**, **Hover Docs**, **Cross-file Go to Definition (`F12`)**, **Find All References (`Shift+F12`)**, **Nav History (`Ctrl+-`)**, **Inlay Hints (`pure`/`stdio`/`fs`/`net`)**, **Embedded Terminal Input**, **Drag-and-Drop File Open**, **New Tab (`+`)**, Quick Open (`Cmd+P`), Command Center, Find & Replace (`Cmd+F`/`Cmd+H`) with Regex (`Opt+R`), Workspace Search (`Cmd+Shift+F`), Explorer New/Rename/Delete/Open Folder, Outline View, Local History / Timeline (`.diteditor-history/` diff), Git Source Control (status, colored diff `Opt+D`, commit, inline diff gutter), Bracket Pair Colorization (`src/brackets.dt`), Sticky Scroll, Snippets (`fn`/`wh`/`if`/`main` + `Tab`), Testing Explorer (`Tests`), Workspace Trust (`Trusted`/`Restricted`), Render Whitespace (`Opt+W`), Word Wrap (`Opt+Z`), Format Document (`Shift+Opt+F`), Rename Symbol (`F2`), Peek Definition (`Opt+F12`), Native Color Picker (`NSColorPanel`), Markdown Preview (`Cmd+Shift+V`), Screencast Mode (`Opt+S`), Pin Tabs (`Opt+P`), Centered Layout (`Opt+C`), Go to Line (`Ctrl+G`), Split Editor (`Cmd+\`), Multi-cursor (`Cmd+D`), Line Ops (`Opt+↑/↓`, `Shift+Opt+↓`), Comment Toggle (`Cmd+/`), Zoom (`Cmd+=`/`-`/`0`), Zen Mode (`Cmd+Shift+Enter`), Code Folding (`src/fold.dt`), Settings/Profiles (`.diteditor.json`, `Cmd+,`), native `.dylib` micro-plugin loader (`dlopen`), MCP ready panel, auto-indent, auto-pair, and minimap
- [x] Keyboard & VT100/ANSI escape decoder (`src/input.dt`) + interactive stdin session (`examples/interactive.dt`)
- [x] 208/208 deterministic unit assertions (`tests/core_test.dt`)
- [ ] Live terminal raw-mode host (no external `stty` needed)
- [ ] Direct file open/save via Dit `@f` effects with CLI path arguments
- [ ] Native GUI host bridge via [DitNative](https://github.com/ditlang/DitNative) & `dit llvm --lib`

## License

Licensed under either of:

- Apache License, Version 2.0 ([LICENSE-APACHE](LICENSE-APACHE) or https://www.apache.org/licenses/LICENSE-2.0)
- MIT License ([LICENSE-MIT](LICENSE-MIT) or https://opensource.org/licenses/MIT)

at your option (`MIT OR Apache-2.0`).
