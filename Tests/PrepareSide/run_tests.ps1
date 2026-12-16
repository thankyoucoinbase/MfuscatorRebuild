# Builds PrepareSideTest.exe, runs it on copies of a Unity Editor's libil2cpp sources and checks the
# outputs. The Editor is only read.
# Usage: powershell -File Tests\PrepareSide\run_tests.ps1 [-UnityEditor <Editor root>]
# The Editor root is the folder that holds Editor\Data; it defaults to $env:MF_UNITY_EDITOR.
param([string]$UnityEditor = $env:MF_UNITY_EDITOR)
$ErrorActionPreference = "Stop"
if (-not $UnityEditor) { Write-Host "Pass -UnityEditor <Editor root> or set MF_UNITY_EDITOR"; exit 1 }

$here = $PSScriptRoot
$vm = Join-Path $UnityEditor "Editor\Data\il2cpp\libil2cpp\vm"
$out = Join-Path $here "Out"
if (-not (Test-Path (Join-Path $vm "GlobalMetadata.cpp"))) { Write-Host "No libil2cpp sources under $vm"; exit 1 }

cmd /c "`"$(Join-Path $here 'build.cmd')`""
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 1 }

if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force $out | Out-Null
& (Join-Path $here "Build\PrepareSideTest.exe") $vm $out
if ($LASTEXITCODE -ne 0) { Write-Host "PrepareSideTest.exe failed"; exit 1 }

python -I (Join-Path $here "check_outputs.py") $out $vm
exit $LASTEXITCODE
