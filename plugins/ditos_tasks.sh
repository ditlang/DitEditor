#!/usr/bin/env bash
# DitEditor / plugins/ditos_tasks.sh
# Cross-repo task wrapper exposing real DitOS CLI and build/packaging scripts
# to DitEditor's PTY shell and task runner.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DITOS_DIR="${DITOS_DIR:-$ROOT/../DitOS}"

usage() {
  cat <<'EOF'
Usage: plugins/ditos_tasks.sh <task> [args...]

Tasks:
  status            Show DitOS path, git HEAD, CLI/tool availability, and artifacts
  doctor            Run ./ditos doctor (toolchain, profiles & source health)
  test              Run ./ditos test (core pure-Dit deterministic assertions)
  test-phases       Run ./ditos test-phases (phase verification suite)
  hw-bindings       Run ./ditos hw-bindings (MMIO / IRQ / firmware manifest)
  ui-bridge         Run ./ditos ui-bridge (DitNative / DitDesktop / ditmotion bridge)
  mkpkg <args...>   Run tools/ditos_mkpkg.sh (pack/verify .ditp packages)
  build-gfx         Run tools/build_gfx_riscv.sh (bare-metal VirtIO-GPU RV32 ELF)
  help              Show this help message

Environment:
  DITOS_DIR         Path to DitOS checkout (default: $ROOT/../DitOS)
EOF
}

require_ditos() {
  if [[ ! -d "$DITOS_DIR" ]]; then
    echo "error: DitOS directory not found at '$DITOS_DIR' (set DITOS_DIR=/path/to/DitOS)" >&2
    exit 1
  fi
}

require_script() {
  local script="$1"
  if [[ ! -x "$script" ]]; then
    echo "error: required executable not found: $script" >&2
    exit 1
  fi
}

cmd="${1:-help}"
if [[ $# -gt 0 ]]; then
  shift
fi

case "$cmd" in
  status)
    echo "=== DitOS Task Plugin Status ==="
    echo "DITOS_DIR : $DITOS_DIR"
    if [[ ! -d "$DITOS_DIR" ]]; then
      echo "state     : MISSING (set DITOS_DIR=/path/to/DitOS)"
      exit 1
    fi
    if [[ -d "$DITOS_DIR/.git" ]] && command -v git >/dev/null 2>&1; then
      echo "git       : $(git -C "$DITOS_DIR" rev-parse --abbrev-ref HEAD) @ $(git -C "$DITOS_DIR" rev-parse --short HEAD)"
    fi
    check_path() {
      local label="$1"
      local path="$2"
      if [[ -x "$path" ]]; then
        echo "  [ok]    $label ($path)"
      elif [[ -e "$path" ]]; then
        echo "  [file]  $label ($path)"
      else
        echo "  [miss]  $label ($path)"
      fi
    }
    check_path "ditos CLI"        "$DITOS_DIR/ditos"
    check_path "doctor tool"      "$DITOS_DIR/tools/ditos_doctor.sh"
    check_path "test-phases tool" "$DITOS_DIR/tools/test_phases.sh"
    check_path "mkpkg tool"       "$DITOS_DIR/tools/ditos_mkpkg.sh"
    check_path "build-gfx tool"   "$DITOS_DIR/tools/build_gfx_riscv.sh"
    check_path "board bindings"   "$DITOS_DIR/profiles/board_bindings.manifest"
    check_path "ui bridge"        "$DITOS_DIR/profiles/ui_bridge.manifest"
    check_path "gfx rv32 ELF"     "$DITOS_DIR/build/ditos-gfx-rv32.elf"
    ;;
  doctor|test|test-phases|hw-bindings|ui-bridge)
    require_ditos
    require_script "$DITOS_DIR/ditos"
    exec "$DITOS_DIR/ditos" "$cmd" "$@"
    ;;
  mkpkg)
    require_ditos
    require_script "$DITOS_DIR/tools/ditos_mkpkg.sh"
    exec "$DITOS_DIR/tools/ditos_mkpkg.sh" "$@"
    ;;
  build-gfx)
    require_ditos
    require_script "$DITOS_DIR/tools/build_gfx_riscv.sh"
    exec "$DITOS_DIR/tools/build_gfx_riscv.sh" "$@"
    ;;
  help|-h|--help)
    usage
    ;;
  *)
    echo "error: unknown task '$cmd'" >&2
    usage >&2
    exit 2
    ;;
esac
