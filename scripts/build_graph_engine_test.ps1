# Builds clap-plugin/graph-engine/render_plan_main.cpp -- a CLI test
# harness (no CLAP SDK involved, plain console app) that loads a plan
# JSON exported from soemdsp-sandbox (see downloadNodeGraphLivePlanJson)
# and renders it to a WAV file via GraphInterpreter, the native mirror of
# the browser's AudioWorklet graph engine. See
# clap-plugin/graph-engine/GraphInterpreter.h for scope/known
# simplifications.
#
# Same toolchain-resolution pattern as build_dsp_proof.ps1 -- clang++
# against the ambient MSVC + Windows SDK install, no CMake.

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$engineDir = Join-Path $root "clap-plugin\graph-engine"
$clangxx = "C:\Program Files\LLVM\bin\clang++.exe"
$nlohmannInclude = Join-Path $root "clap-plugin\third_party"
$oscillatorSource = Join-Path $root "native_modules\basic_oscillator\basic_oscillator.cpp"

if (-not (Test-Path (Join-Path $nlohmannInclude "nlohmann\json.hpp"))) {
    throw "nlohmann/json.hpp not found under $nlohmannInclude -- vendor it first (single-header release from https://github.com/nlohmann/json)."
}
if (-not (Test-Path $oscillatorSource)) {
    throw "basic_oscillator.cpp not found at $oscillatorSource"
}

$msvcRoot = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\2022\*\VC\Tools\MSVC" -Directory -ErrorAction Stop |
    Select-Object -First 1
$msvcVersion = Get-ChildItem $msvcRoot.FullName -Directory | Sort-Object Name -Descending | Select-Object -First 1
$msvcInclude = Join-Path $msvcVersion.FullName "include"
$msvcLib = Join-Path $msvcVersion.FullName "lib\x64"

$sdkRoot = "C:\Program Files (x86)\Windows Kits\10"
$sdkVersion = Get-ChildItem (Join-Path $sdkRoot "Lib") -Directory | Sort-Object Name -Descending | Select-Object -First 1
$sdkIncludeUcrt = Join-Path $sdkRoot "Include\$($sdkVersion.Name)\ucrt"
$sdkIncludeShared = Join-Path $sdkRoot "Include\$($sdkVersion.Name)\shared"
$sdkIncludeUm = Join-Path $sdkRoot "Include\$($sdkVersion.Name)\um"
$sdkLibUm = Join-Path $sdkRoot "Lib\$($sdkVersion.Name)\um\x64"
$sdkLibUcrt = Join-Path $sdkRoot "Lib\$($sdkVersion.Name)\ucrt\x64"

$sources = @(
    "render_plan_main.cpp",
    "GraphInterpreter.cpp",
    "PlanLoader.cpp",
    "WavWriter.cpp",
    "modules\OscModule.cpp"
)

Push-Location $engineDir
try {
    & $clangxx -std=c++17 -O2 `
        -I $nlohmannInclude `
        -isystem $msvcInclude -isystem $sdkIncludeUcrt -isystem $sdkIncludeShared -isystem $sdkIncludeUm `
        -o render_plan.exe @sources $oscillatorSource `
        -L $msvcLib -L $sdkLibUm -L $sdkLibUcrt
    if ($LASTEXITCODE -ne 0) { throw "clang++ build failed" }
} finally {
    Pop-Location
}

Write-Host ""
Write-Host "Built: $engineDir\render_plan.exe"
Write-Host "Usage: $engineDir\render_plan.exe <plan.json> <output.wav> [durationSeconds]"
