@echo off
setlocal
for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "vs=%%i"
if not defined vs exit /b 1
call "%vs%\VC\Auxiliary\Build\vcvarsall.bat" x86
if errorlevel 1 exit /b 1
call tests\build_win32.cmd %1
if errorlevel 1 exit /b 1
for %%E in (onemax_mt19937 pso_sphere pso_fit pso_hybrid mitchell dejong list_sequence tree_expression) do (
    python tests\run_example.py windows\%1\%%E.exe
    if errorlevel 1 exit /b 1
)
python tests\run_tests.py --bin-dir windows\%1 --reports tests\reports\%1
if errorlevel 1 exit /b 1
for %%i in (all5s all5s_allele_ranges) do (
    windows\%1\example-%%i.exe > windows\%1\%%i.log
    if errorlevel 1 exit /b 1
    findstr /C:"With score = 1.000000" windows\%1\%%i.log || exit /b 1
)
