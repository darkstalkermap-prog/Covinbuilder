@echo off
rem Arcane Realms - build and run the engine-independent core tests with Microsoft's compiler
rem (the Windows counterpart of run_tests.sh). Run from any folder:
rem
rem     Tests\Core\run_tests_msvc.bat
rem
rem Finds Visual Studio through vswhere; set VCVARS to vcvars64.bat to use a particular install.
setlocal enabledelayedexpansion
set "HERE=%~dp0"
set "OUT=%TEMP%\arcane_core_tests"
if not exist "%OUT%" mkdir "%OUT%"

if not defined VCVARS (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    for /f "usebackq delims=" %%I in (`"!VSWHERE!" -latest -products * -property installationPath`) do set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
)
if not exist "%VCVARS%" (
    echo Could not find vcvars64.bat. Install Visual Studio with C++ or set VCVARS.
    exit /b 2
)
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%VCVARS%" >nul

set FAILED=0
for %%T in (test_core test_puzzles test_knowledge test_economy test_textiles test_items test_grimoire test_mechanisms test_delve test_sculpt) do (
    cl /nologo /std:c++17 /O2 /EHsc /W4 /WX /wd4100 /wd4127 /D_CRT_SECURE_NO_WARNINGS "%HERE%%%T.cpp" /Fe:"%OUT%\%%T.exe" /Fo:"%OUT%\\" >"%OUT%\%%T.build.txt"
    if errorlevel 1 (
        type "%OUT%\%%T.build.txt"
        echo BUILD FAILED: %%T
        set FAILED=1
    ) else (
        "%OUT%\%%T.exe"
        if errorlevel 1 set FAILED=1
    )
)
exit /b %FAILED%
