# DitOS Task Plugin for DitEditor

`plugins/ditos_tasks.sh` connects `DitEditor` to a sibling `DitOS` checkout so
developers can run kernel checks, phase tests, packaging, hardware binding
inspections, and VirtIO-GPU builds directly from the `DitEditor` PTY shell or
task runner.

## Configuration

By default the script targets `$ROOT/../DitOS` (where `$ROOT` is the
`DitEditor` repository root). Override it with `DITOS_DIR` if your checkout
lives elsewhere:

```sh
export DITOS_DIR=/path/to/DitOS
```

## Available Tasks

| Task | Underlying Command | Purpose |
|------|--------------------|---------|
| `status` | local inspection | Check `DITOS_DIR`, git HEAD, tool availability, and built ELF status |
| `doctor` | `./ditos doctor` | Check toolchain, profiles, and source health |
| `test` | `./ditos test` | Compile and run core pure-Dit deterministic assertions |
| `test-phases` | `./ditos test-phases` | Run the DitOS phase verification suite |
| `hw-bindings` | `./ditos hw-bindings` | Print MMIO, IRQ, and vendor firmware bindings from `profiles/board_bindings.manifest` |
| `ui-bridge` | `./ditos ui-bridge` | Print `DitNative` / `DitDesktop` / `ditmotion` bridge entries from `profiles/ui_bridge.manifest` |
| `mkpkg <args...>` | `tools/ditos_mkpkg.sh <args...>` | Pack or verify `.ditp` packages |
| `build-gfx` | `tools/build_gfx_riscv.sh` | Build the bare-metal RISC-V VirtIO-GPU image (`build/ditos-gfx-rv32.elf`) |

## Invoking from the DitEditor PTY Shell

From the `DitEditor` workspace root inside the integrated PTY terminal:

```sh
./plugins/ditos_tasks.sh status
./plugins/ditos_tasks.sh doctor
./plugins/ditos_tasks.sh test
./plugins/ditos_tasks.sh test-phases
./plugins/ditos_tasks.sh hw-bindings
./plugins/ditos_tasks.sh ui-bridge
./plugins/ditos_tasks.sh mkpkg pack hello ./plugins/hello_plugin.dt /tmp/hello.ditp --perms 0x03 --version 1
./plugins/ditos_tasks.sh mkpkg verify /tmp/hello.ditp
./plugins/ditos_tasks.sh build-gfx
```

With an explicit checkout path:

```sh
DITOS_DIR=~/src/DitOS ./plugins/ditos_tasks.sh status
```

## Note on Micro-Plugins

`plugins/hello_plugin.dt` remains the sample native `.dylib` micro-plugin built
via `dit build --plugin`. `plugins/ditos_tasks.sh` is a shell task wrapper for
cross-repo `DitOS` workflows and does not alter `DitEditor`'s native plugin ABI.
