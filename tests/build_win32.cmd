@echo off
setlocal
rem Run from the repository root in an x86 Visual Studio developer prompt.
if /i "%~1"=="Debug" (
    set "crt=/MDd /Od"
) else if /i "%~1"=="Release" (
    set "crt=/MD /O2"
) else (
    echo Usage: tests\build_win32.cmd Debug ^| Release
    exit /b 2
)
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x86" (
    echo Use the x86 Native Tools Command Prompt.
    exit /b 2
)
set "out=windows\%~1"
if not exist "%out%" mkdir "%out%"
echo SDK %WindowsSDKVersion% MSVC %VCToolsVersion% > "%out%\build.log"
msbuild windows\gaul-windows.slnx /t:Rebuild /p:Platform=Win32 /p:Configuration=%~1 /v:m >> "%out%\build.log" 2>&1
if errorlevel 1 goto failed
for %%F in (tests\test_*.c) do (
    cl /nologo %crt% /DWIN32 /Isrc /Iutil "%%F" "%out%\gaul-windows.lib" /Fo"%out%\%%~nF.obj" /Fe"%out%\%%~nF.exe" >> "%out%\build.log" 2>&1
    if errorlevel 1 goto failed
)
for %%E in (onemax_mt19937 pso_sphere pso_fit pso_hybrid mitchell dejong list_sequence tree_expression) do (
    cl /nologo %crt% /DWIN32 /Isrc /Iutil examples\%%E.c "%out%\gaul-windows.lib" /Fo"%out%\%%E.obj" /Fe"%out%\%%E.exe" >> "%out%\build.log" 2>&1
    if errorlevel 1 goto failed
)
echo Built %out%
exit /b 0
:failed
type "%out%\build.log"
exit /b 1
