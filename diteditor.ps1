# DitEditor / diteditor.ps1
# Cross-platform Windows PowerShell build & test runner for DitEditor (pure Dit + clang).
param(
    [Parameter(Position = 0)]
    [string]$Cmd = "help"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

$Ditc = if ($env:DITC) { $env:DITC } else { Join-Path $Root "..\Dit\build\ditc.exe" }
if (-not (Test-Path $Ditc)) {
    $alt = Join-Path $Root "..\Dit\build\ditc"
    if (Test-Path $alt) { $Ditc = $alt }
}

function Expand-DitSource([string]$Entry, [string]$OutFile) {
    $code = @"
import pathlib, re, sys
seen = set()
def expand(p):
    p = pathlib.Path(p).resolve()
    if p in seen: return ""
    seen.add(p)
    out = []
    for line in p.read_text(encoding="utf-8").splitlines():
        m = re.match(r"^u\s+(\S+)", line)
        if m:
            out.append(expand(m.group(1)))
        elif line.strip().startswith(";;") or line.strip().startswith("#"):
            continue
        elif line.strip():
            out.append(line)
    return "\n".join(out)
pathlib.Path(sys.argv[2]).write_text(expand(sys.argv[1]) + "\n", encoding="utf-8")
"@
    python3 -c $code $Entry $OutFile
}

New-Item -ItemType Directory -Force -Path "build" | Out-Null

switch ($Cmd) {
    "engine" {
        Expand-DitSource "src/engine.dt" "build/engine.expanded.dt"
        Get-Content "build/engine.expanded.dt" -Raw | & $Ditc > "build/dit_engine.ll"
        clang -O2 -Wno-override-module -c -x ir "build/dit_engine.ll" -o "build/dit_engine.obj"
        Write-Host "Built build/dit_engine.obj"
    }
    "cli" {
        & $MyInvocation.MyCommand.Path engine
        clang -O2 "desktop/cli_main.c" "desktop/lsp_client.c" "desktop/pty_shell.c" "desktop/platform_tui.c" "desktop/tui_main.c" "desktop/dit_refactor.c" "desktop/dit_tools.c" "desktop/dit_git_prof.c" "desktop/dit_ai_edit.c" "desktop/dit_ai_agent.c" "build/dit_engine.obj" -o "build/diteditor-cli.exe"
        & ".\build\diteditor-cli.exe"
    }
    "test" {
        Expand-DitSource "tests/core_test.dt" "build/core_test.expanded.dt"
        Get-Content "build/core_test.expanded.dt" -Raw | & $Ditc > "build/core_test.ll"
        clang -O2 -Wno-override-module -x ir "build/core_test.ll" -o "build/core_test.exe"
        & ".\build\core_test.exe"
    }
    default {
        Write-Host "DitEditor Windows CLI"
        Write-Host "Usage: .\diteditor.ps1 [engine|cli|test]"
    }
}
