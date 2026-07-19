# Builds both Tauri sidecar binaries (the sandbox server and the CLAP
# plugin host companion) via PyInstaller and drops them into
# src-tauri/binaries/<name>-<target-triple>.exe, matching Tauri's
# externalBin naming requirement (see src-tauri/tauri.conf.json).
#
# Re-run this whenever server.py or tools/webui-clap-host/webui_clap_host.py
# change -- nothing else regenerates these automatically.

param(
    [string]$TargetTriple = "x86_64-pc-windows-msvc"
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$BinariesDir = Join-Path $RepoRoot "src-tauri\binaries"

function Build-Sidecar([string]$Name, [string]$SpecFile) {
    Write-Host "Building sidecar '$Name' from $SpecFile ..."
    Push-Location $BinariesDir
    try {
        python -m PyInstaller --noconfirm $SpecFile
    } finally {
        Pop-Location
    }
    $builtExe = Join-Path $BinariesDir "dist\$Name.exe"
    if (!(Test-Path -LiteralPath $builtExe)) {
        throw "Expected PyInstaller output not found: $builtExe"
    }
    $destExe = Join-Path $BinariesDir "$Name-$TargetTriple.exe"
    Copy-Item -LiteralPath $builtExe -Destination $destExe -Force
    Write-Host "  -> $destExe"
}

Build-Sidecar -Name "soemdsp-server" -SpecFile "soemdsp-server.spec"
Build-Sidecar -Name "soemdsp-clap-host" -SpecFile "webui-clap-host.spec"

Write-Host "Both sidecars built."
