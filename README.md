# DitEditor

An ultra-compact, deterministic code editor — designed as a lightweight alternative to **Visual Studio Code** — written **purely in [Dit](https://github.com/ditlang/Dit)**.

Instead of shipping Electron, Chromium, Node.js, and hundreds of megabytes of JavaScript, **DitEditor** compiles its gap buffer, line index, selection/viewport state, undo/redo stack, syntax lexer, search/bracket matcher, multi-tab manager, split-pane layout, bracket diagnostics, VT100 keyboard decoder, command palette, file I/O helpers, theme tokens, ANSI renderer, test runner, coverage, profiler, composer, checkpoint ring, and **pure-Dit VS Code desktop window rasterizer** straight into a standalone native binary (**~115–128 KB** CLI, **~95–102 KB** headless GUI engine) with zero Electron and zero external runtime dependencies.

## Ecosystem Architecture

```text
ditlang/Dit          → Compiler & language (ARM64 bootstrap, LLVM IR, C-ABI --lib)
ditlang/DitNative    → Cross-platform UI framework (React Native / Flutter alternative)
ditlang/DitDesktop   → Desktop windowing & OS shell (window, vector icons, dialogs, clipboard)
ditlang/DitEditor    → VS Code / Cursor alternative built on Dit + DitDesktop
```

## Screenshots (960×560)

### Live Editor (Real Text — 8×12 Font)

Rendered by `desktop/ditdesktop_app.c` + `desktop/font8x12.c` on top of the pure-Dit `DitDesktop` engine (with `Ctrl+Space` Autocomplete, `Ctrl+F`/`Ctrl+Shift+F` Search, `Ctrl+P`/`Ctrl+Shift+P` Quick Open/Command Palette, `Ctrl+K` Inline AI Edit with diff preview, Checkpoints/Rollback, and Terminal Auto-Fix):

![DitEditor Live Editor](docs/desktop_live.png)

### Pure-Dit Reactive Desktop Window (`desktop_v2`)

Rendered by standalone pure-Dit `src/desktop_v2.dt` (`dit_f45(x, y, active_tab, active_panel)` reactive across `TERM`, `DEBUG`, `TASKS` + Kanban, `MERGE`, `AI`):

![DitEditor Pure-Dit Desktop v2](docs/desktop_v2.png)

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
- **`src/test_runner.dt`** (`f197..f199`): Pure-Dit test runner pass/fail aggregator.
- **`src/composer.dt`** (`f203..f206`): Pure-Dit multi-file AI Composer plan state tracker.
- **`src/checkpoint.dt`** (`f207..f209`): Pure-Dit checkpoint ring metadata for instant rollback.
- **`src/coverage.dt`** (`f247..f250`): Pure-Dit line coverage tracker and percentage calculator.
- **`src/profiler.dt`** (`f251..f255`): Pure-Dit CPU flamegraph & memory allocation tracker.
- **`src/font_v2.dt` & `src/desktop_v2.dt`** (`f10..f14`, `f20..f51`): Standalone pure-Dit `DitDesktop` reactive window renderer (`dit_f45`).
- **Cross-platform C99 host helpers (`desktop/`)**: `lsp_client` (real POSIX stdio JSON-RPC), `pty_shell` (real POSIX `openpty`/`fork`), `platform_tui`, `font8x12` (full 95 printable ASCII glyphs), `dit_refactor` (AST/dead-code scan, SSR, auto-import, postfix), `dit_tools` (SQL schema diff, HTTP `.http` client, coverage), `dit_git_prof` (shelve, 3-way merge, cherry-pick, flamegraph), `dit_ai_edit` (Next-Edit, inline diff preview, checkpoints, `@mentions`, terminal auto-fix), and `dit_ai_agent` (local RAG index, multi-file composer, MCP JSON-RPC), verified by GitHub Actions CI across **Linux, macOS, and Windows** (`.github/workflows/ci.yml`).

## DitEditor vs Visual Studio Code vs Cursor

| | Visual Studio Code | Cursor | DitEditor |
| --- | --- | --- | --- |
| Authoring language | TypeScript / JS | TypeScript / JS (VS Code fork) | Pure [Dit](https://github.com/ditlang/Dit) (`.dt`) + thin C99 OS shims |
| Runtime | Electron (Chromium + Node.js) | Electron + AI extensions | None — standalone native binary |
| Executable size (Linux) | ~350–450 MB installed | ~400–550 MB installed | **`diteditor-cli`: 128 KB** (115 KB stripped) · **`diteditor-dd-check`: 102 KB** (95 KB stripped) |
| Type & effect checking | TypeScript | TypeScript | Built-in `dit check` (`@i` effect enforcement) |
| Current status | Production | Production | Alpha (**44 `.dt` files** in `src/`, cross-platform CLI + DitDesktop bridge, macOS AppKit host, CI matrix) |

## Benchmark (Storage, RAM & Startup)

Measured on Linux `x86_64` (`ditc` + `clang`) for the current pure-Dit engine (`src/engine.dt`, **44 `.dt` files** in `src/`) vs. typical desktop Visual Studio Code and Cursor figures:

| Metric | DitEditor (`linux x86_64` measured) | Visual Studio Code (typical) | Cursor (typical) |
| --- | --- | --- | --- |
| Engine object (`build/dit_engine.o`) | **81 KB** (`82,464 B`) — `text` 36,567 B, `data` 0 B, `bss` 16 B | Bundled in Electron/JS | Bundled in Electron/JS |
| Pure-Dit UI (`build/desktop_v2.o`) | **18 KB** (`18,176 B`) — `text` 12,161 B, `data` 0 B, `bss` 0 B | DOM / Canvas / CSS | DOM / Canvas / CSS |
| CLI binary (`build/diteditor-cli`) | **128 KB** (`131,064 B`, stripped **115 KB**) — `data` 1,072 B, `bss` 24 B | Installer ~100–120 MB; installed **~350–450 MB** | Installed **~400–550 MB** |
| Headless GUI check (`build/diteditor-dd-check`) | **102 KB** (`104,368 B`, stripped **95 KB**) — `bss` 860 KB static framebuffer | — | — |
| Source footprint | `src/`: **208 KB** · `desktop/`: **496 KB** | Multi-GB with deps/extensions | Multi-GB with deps/extensions |
| Idle RAM | **~1 KB** static (`diteditor-cli`) / **< 1 MB** (`dd-check` framebuffer) | **~300–600 MB** idle (**1–2+ GB** active) | **~400–900 MB** idle (**1.5–3+ GB** active) |
| Startup + self-test (cold) | **< 5 ms** (native binary) | **~1–3 s** | **~1–3 s** |

> **Note:** On Linux, the GUI (`dd-app`) dynamically links to system `libc` and `libgtk-4`, so binary numbers reflect DitEditor's own executable footprint without Chromium, Node.js, or bundled marketplace extensions.

Reproduce locally:

```sh
./diteditor check && ./diteditor test && ./diteditor cli && ./diteditor dd-check
ls -la build/dit_engine.o build/desktop_v2.o build/diteditor-cli build/diteditor-dd-check
size build/dit_engine.o build/desktop_v2.o build/diteditor-cli build/diteditor-dd-check
```

## Quickstart

Requires the [Dit](https://github.com/ditlang/Dit) compiler (`dit` on `PATH`, at `../Dit/dit`, or via `DIT=/path/to/dit`).

```sh
./diteditor list                   # List core modules and examples
./diteditor check                  # Type & effect check src/engine.dt (via ditc + clang)
./diteditor test                   # Run 208/208 deterministic assertions
./diteditor cli                    # Build & run cross-platform CLI host + self-test
./diteditor dd-check               # Build & verify DitDesktop + live editor headless check
./diteditor dd-app                 # Build native DitDesktop GUI app (requires GTK4 on Linux / AppKit on macOS)
./diteditor app                    # Build & launch native macOS DitEditor.app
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
