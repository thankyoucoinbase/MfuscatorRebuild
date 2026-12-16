# Builds TestModifySide.exe from Source/Native/Src (all modules, A's included), the compiled
# ThirdParty MSuEncLib and TestMain.cpp, then runs Tests 1-4 and inverts Test 1 with
# decrypt_metadata.py.
# Usage: powershell -File Tests\ModifySide\run_tests.ps1 [-UnityEditor <Editor root>]
# The Editor root (the folder that holds Editor\Data) is only read; it defaults to $env:MF_UNITY_EDITOR.
param([string]$UnityEditor = $env:MF_UNITY_EDITOR)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$root = Split-Path (Split-Path $here -Parent) -Parent
$out = Join-Path $here "Out"
$obj = Join-Path $here "Obj"
$key = "MfTestKey_0123456789"
if (-not $UnityEditor) { Write-Host "Pass -UnityEditor <Editor root> or set MF_UNITY_EDITOR"; exit 1 }
$stockHeader = Join-Path $UnityEditor "Editor\Data\il2cpp\libil2cpp\vm\GlobalMetadataFileInternals.h"
$decryptor = Join-Path $root "Tools\MetadataDecryptor\decrypt_metadata.py"
$vcvars = Join-Path $root "Scripts\vcvars.cmd"

New-Item -ItemType Directory -Force $obj | Out-Null
$src = @(Get-ChildItem (Join-Path $root "Source\Native\Src") -Filter *.cpp | ForEach-Object { $_.FullName })
$src += Join-Path $root "Source\Native\ThirdParty\MSuEncLib.cpp"
$src += Join-Path $here "TestMain.cpp"
$list = ($src | ForEach-Object { "`"$_`"" }) -join " "
$inc = "/I`"$root\Source\Native\Include`" /I`"$root\Source\Native\Generated`""
$flags = "/nologo /std:c++17 /EHsc /O2 /MT /W3 /utf-8 /permissive- /constexpr:steps10000000 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /D_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING"
$exe = Join-Path $obj "TestModifySide.exe"
cmd /c "`"$vcvars`" >nul 2>nul && cl $flags $inc $list /Fo`"$obj\\`" /Fe`"$exe`" /link /SUBSYSTEM:CONSOLE"
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 1 }

python -I (Join-Path $here "gen_fixture.py") $out $stockHeader
if ($LASTEXITCODE -ne 0) { exit 1 }

& $exe $out $key
$testExit = $LASTEXITCODE

$meta = Join-Path $out "Android\unityLibrary\src\main\assets\bin\Data\Managed\Metadata\global-metadata.dat"
$vm = Join-Path $out "Editor\Editor\Data\il2cpp\libil2cpp\vm"
$restored = Join-Path $out "metadata_restored.dat"
python -I $decryptor --key $key --patched-header (Join-Path $vm "GlobalMetadataFileInternals.h") `
    --original-header (Join-Path $vm "GlobalMetadataFileInternals.ho") --version 31 $meta $restored
if ($LASTEXITCODE -ne 0) { Write-Host "[FAIL] decrypt_metadata.py"; exit 1 }

$a = [IO.File]::ReadAllBytes((Join-Path $out "metadata_original.dat"))
$b = [IO.File]::ReadAllBytes($restored)
$same = ($a.Length -eq $b.Length)
if ($same) { for ($i = 0; $i -lt $a.Length; $i++) { if ($a[$i] -ne $b[$i]) { $same = $false; Write-Host "first difference at $i"; break } } }
if ($same) { Write-Host "[PASS] Test 1 inverse: restored metadata is byte-identical ($($a.Length) bytes)" }
else { Write-Host "[FAIL] Test 1 inverse: restored metadata differs ($($a.Length) vs $($b.Length) bytes)" }

if ($same -and $testExit -eq 0) { Write-Host "ALL MODIFY-SIDE TESTS PASSED"; exit 0 }
exit 1
