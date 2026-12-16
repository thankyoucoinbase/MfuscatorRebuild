# Compiles the given source files only (/c), with the same flags as the DLL build, into a private
# object folder. Lets one module be checked before the others exist.
# Usage: powershell -File Scripts\compile_check.ps1 -Out Build\CheckA Source\Native\Src\Random.cpp ...
param(
    [Parameter(Mandatory = $true)][string]$Out,
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$Files
)
$root = Split-Path $PSScriptRoot -Parent
$vcvars = Join-Path $PSScriptRoot "vcvars.cmd"
$obj = Join-Path $root $Out
New-Item -ItemType Directory -Force $obj | Out-Null
$inc = "/I`"$root\Source\Native\Include`" /I`"$root\Source\Native\Generated`""
$flags = "/nologo /c /std:c++17 /EHsc /O2 /MT /W3 /utf-8 /permissive- /constexpr:steps10000000 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /D_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING"
$list = ($Files | ForEach-Object { "`"" + (Join-Path $root $_) + "`"" }) -join " "
cmd /c "`"$vcvars`" >nul 2>nul && cl $flags $inc $list /Fo`"$obj\\`""
exit $LASTEXITCODE
