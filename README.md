# DitEditor

A lightweight, native code editor written in [Dit](https://github.com/ditlang/Dit) — built for people who love fast tools and want to see how far you can push a code editor without Electron.

No Chromium, no Node.js, no gigabytes of JavaScript. The core engine and UI renderer compile straight to native code, keeping the CLI binary around **128 KB** (115 KB stripped) and cold startup under **5 ms**.

---

## Screenshots

**Live Editor** (`desktop/ditdesktop_app.c` + 8×12 bitmap font)

![DitEditor Live Editor](docs/desktop_live.png)

**Pure-Dit Reactive Window** (`src/desktop_v2.dt` — bottom panels: `TERM`, `DEBUG`, `TASKS`, `MERGE`, `AI`)

![DitEditor Pure-Dit Desktop v2](docs/desktop_v2.png)

---

## How it fits together

DitEditor is part of the Dit ecosystem:

```text
ditlang/Dit          Compiler & language (ARM64 bootstrap, LLVM IR, C-ABI --lib)
ditlang/DitOS        Universal bare-metal microkernel OS (`plugins/ditos_tasks.sh`)
ditlang/DitShield    Bare-metal security microkernel & 9-language SDK
ditlang/DitNative    Cross-platform UI framework
ditlang/DitDesktop   Windowing & OS shell (window, vector icons, dialogs, clipboard)
ditlang/DitEditor    This repo — native code editor built on Dit + DitDesktop
```

Most of the editor logic lives in pure `.dt` files under `src/` (44 files), paired with small C99 helpers under `desktop/` for OS integration (POSIX PTY, LSP stdio JSON-RPC, bitmap font, refactoring/tools, and AI workflows).

---

## Quickstart

You'll need the [Dit](https://github.com/ditlang/Dit) compiler (`dit` on `PATH`, at `../Dit/dit`, or via `DIT=/path/to/dit`).

```sh
./diteditor check        # Type & effect check src/engine.dt (ditc + clang)
./diteditor test         # Run unit tests (208/208 passing)
./diteditor cli          # Build & run the cross-platform CLI host
./diteditor dd-check     # Run headless DitDesktop + live editor check
```

Other handy commands:

```sh
./diteditor dd-app       # Build native GUI app (GTK4 on Linux / AppKit on macOS)
./diteditor app          # Build & launch native macOS DitEditor.app
./diteditor desktop      # Render 960×560 pure-Dit window to PPM/PNG
./diteditor run          # Run the ANSI terminal editor demo
./diteditor interactive  # Launch stdin-driven interactive editing session
```

**Keyboard shortcuts:** `Ctrl+S` save · `Ctrl+Z` / `Ctrl+Y` undo/redo · `Ctrl+F` find · `Ctrl+Shift+F` search workspace · `Ctrl+P` quick open · `Ctrl+Shift+P` command palette · `Ctrl+Space` autocomplete · `Ctrl+K` inline AI edit · `Ctrl+B` sidebar · `Ctrl+Q` quit.

---

## Size & Performance

Measured on Linux `x86_64` (`ditc` + `clang`). VS Code and Cursor numbers are typical desktop installs for comparison.

| | DitEditor | VS Code | Cursor |
| --- | --- | --- | --- |
| **Runtime** | Native binary | Electron (Chromium + Node.js) | Electron + AI extensions |
| **Install / Binary** | **128 KB** CLI (115 KB stripped) · **102 KB** headless GUI check | ~350–450 MB | ~400–550 MB |
| **Engine object** | **81 KB** (`dit_engine.o`) · **18 KB** (`desktop_v2.o`) | — | — |
| **Idle RAM** | ~1 KB static (CLI) · < 1 MB framebuffer (`dd-check`) | ~300–600 MB | ~400–900 MB |
| **Cold startup** | **< 5 ms** | ~1–3 s | ~1–3 s |

> On Linux, the full GUI (`dd-app`) dynamically links against system `libc` and `libgtk-4`. Numbers above reflect DitEditor's own executable footprint without Chromium, Node.js, or bundled extensions.

To reproduce locally:

```sh
./diteditor check && ./diteditor test && ./diteditor cli && ./diteditor dd-check
size build/dit_engine.o build/desktop_v2.o build/diteditor-cli build/diteditor-dd-check
```

---

## What's inside

### Pure-Dit Core (`src/`)

- **Editing & Navigation** — `buffer.dt` (gap buffer), `lines.dt`, `cursor.dt` (selection & viewport), `undo.dt`, `utf8.dt`, `fold.dt`, `brackets.dt`
- **UI & Input** — `render.dt` (ANSI renderer), `theme.dt` (Dark+/Light+), `tabs.dt`, `layout.dt`, `input.dt` (VT100/ANSI keys), `palette.dt`, `command.dt`, `desktop_v2.dt` & `font_v2.dt` (reactive window renderer)
- **Language & Search** — `syntax.dt`, `search.dt`, `search_ext.dt`, `diag.dt`, `emmet.dt`, `lsp.dt`
- **IDE Workflows** — `debug.dt`, `dap.dt`, `pty.dt`, `tasks.dt`, `kanban.dt`, `merge.dt`, `notebook.dt`, `session.dt`, `watcher.dt`, `fs.dt`, `remote.dt`, `collab.dt`, `a11y.dt`
- **Testing, Profiling & AI State** — `test_runner.dt`, `coverage.dt`, `profiler.dt`, `composer.dt`, `checkpoint.dt`, `ai.dt`

### C99 Host Helpers (`desktop/`)

Thin native shims where direct OS access or string/JSON formatting makes more sense:

- `lsp_client` — POSIX stdio JSON-RPC framing & process management
- `pty_shell` — POSIX `openpty` / `fork` terminal bridge
- `platform_tui` & `font8x12` — terminal capabilities & printable ASCII bitmap font
- `dit_refactor` & `dit_tools` — dead-code scan, SSR, auto-import, postfix, SQL diff, `.http` client
- `dit_git_prof` — shelve, 3-way merge, cherry-pick, flamegraph rendering
- `dit_ai_edit` & `dit_ai_agent` — inline diff preview, next-edit prediction, checkpoints, `@mentions`, terminal auto-fix, local RAG index, multi-file composer, MCP JSON-RPC

---

## Status

DitEditor is an **alpha** project built in the open. It builds locally on Linux, macOS (`./diteditor` + native AppKit `desktop/main.m`), and Windows (`.\diteditor.ps1`), alongside the cross-platform `DitDesktop` and CLI hosts.

## License

Dual-licensed under either of [Apache-2.0](LICENSE-APACHE) or [MIT](LICENSE-MIT), at your option.
