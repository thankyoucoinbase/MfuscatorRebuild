@echo off
rem Sets up the x64 MSVC environment, found with vswhere so no install path is assumed.
rem Prefers Visual Studio 2022 (the verified toolset: VS 2026's 14.51 compiler runs out of heap on the
rem compile-time S_O payload literals), then falls back to the newest install with the C++ tools.
rem Override the version range with MF_VS_VERSION, e.g. set MF_VS_VERSION=[18.0,19.0).
rem Call it with "call", then run cl in the same cmd.
set "MF_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%MF_VSWHERE%" (
    echo vswhere.exe not found: install Visual Studio 2022 with the C++ workload. 1>&2
    exit /b 1
)
if not defined MF_VS_VERSION set "MF_VS_VERSION=[17.0,18.0)"

rem Delayed expansion: the ")" in the version range would otherwise end the for block.
setlocal EnableDelayedExpansion
set "VSDIR="
for /f "usebackq delims=" %%i in (`"!MF_VSWHERE!" -latest -products * -version !MF_VS_VERSION! -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR for /f "usebackq delims=" %%i in (`"!MF_VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
endlocal & set "MF_VSDIR=%VSDIR%"

if not defined MF_VSDIR (
    echo No Visual Studio with the x64 C++ tools was found. 1>&2
    exit /b 1
)
call "%MF_VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
