# Builds Mfuscator.dll (x64, Release, static CRT) with MSVC (found by Scripts\vcvars.cmd), CMake and Ninja.
# Usage: powershell -File Scripts\build.ps1 [-BuildDir Build\Release] [-Config Release]
param(
    [string]$BuildDir = "Build\Release",
    [string]$Config = "Release"
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$vcvars = Join-Path $PSScriptRoot "vcvars.cmd"
$out = Join-Path $root $BuildDir

python -I (Join-Path $root "Scripts\gen_payloads.py") (Join-Path $root "Source\Native\Payloads") (Join-Path $root "Source\Native\Generated\Payloads.inc")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$cmd = "`"$vcvars`" >nul && cmake -S `"$root`" -B `"$out`" -G Ninja -DCMAKE_BUILD_TYPE=$Config >nul && cmake --build `"$out`""
cmd /c $cmd
exit $LASTEXITCODE
