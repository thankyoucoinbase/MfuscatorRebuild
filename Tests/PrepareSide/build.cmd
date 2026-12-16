@echo off
rem Builds PrepareSideTest.exe from the owner-A sources plus the stand-ins in PrepareSideTest.cpp.
setlocal
set ROOT=%~dp0..\..
set OBJ=%~dp0Build
if not exist "%OBJ%" mkdir "%OBJ%"
call "%ROOT%\Scripts\vcvars.cmd" || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /W3 /utf-8 /permissive- /constexpr:steps10000000 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /D_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING ^
 /I"%ROOT%\Source\Native\Include" /I"%ROOT%\Source\Native\Generated" ^
 "%~dp0PrepareSideTest.cpp" ^
 "%ROOT%\Source\Native\Src\TextUtil.cpp" "%ROOT%\Source\Native\Src\Random.cpp" "%ROOT%\Source\Native\Src\XorArray.cpp" ^
 "%ROOT%\Source\Native\Src\PatchHeader.cpp" "%ROOT%\Source\Native\Src\PatchGlobalMetadata.cpp" "%ROOT%\Source\Native\Src\Prepare.cpp" ^
 /Fo"%OBJ%\\" /Fe"%OBJ%\PrepareSideTest.exe"
exit /b %ERRORLEVEL%
