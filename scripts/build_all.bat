@echo off
rem ============================================================
rem  Hotkey Detective - one-click build & package script
rem  Builds x64 + x86, then assembles the dist\ release folder.
rem  Run from a normal cmd window (no VS dev shell required).
rem ============================================================
setlocal
cd /d "%~dp0.."

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
rem Fallbacks for environments where ProgramFiles(x86) is not defined
rem (e.g. when launched from Git Bash, which strips the variable).
if not exist "%VSWHERE%" set "VSWHERE=C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=C:\Program Files\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found. Please install Visual Studio 2022 or later.
    exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set "VS=%%i"
if not defined VS (
    echo [ERROR] No Visual Studio installation found.
    exit /b 1
)
echo Using Visual Studio at: %VS%

call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Failed to initialize the Visual Studio developer environment.
    exit /b 1
)

echo.
echo === [1/3] Building x64 ===
if not exist build-x64 mkdir build-x64
pushd build-x64
cmake -A x64 .. || (popd & exit /b 1)
cmake --build . --config Release || (popd & exit /b 1)
popd

echo.
echo === [2/3] Building x86 ===
if not exist build-x86 mkdir build-x86
pushd build-x86
cmake -A Win32 .. || (popd & exit /b 1)
cmake --build . --config Release || (popd & exit /b 1)
popd

echo.
echo === [3/3] Assembling dist ===
if exist dist rmdir /s /q dist
mkdir dist\x86
copy /y "build-x64\detective\Release\Hotkey Detective.exe" dist\ >nul
copy /y "build-x64\hook\Release\hook64.dll" dist\ >nul
copy /y "build-x86\helper\Release\HkdHelper32.exe" dist\x86\ >nul
copy /y "build-x86\hook\Release\hook32.dll" dist\x86\ >nul

echo.
echo Done! Release files are in: %CD%\dist
echo   dist\Hotkey Detective.exe   (x64 main program)
echo   dist\hook64.dll
echo   dist\x86\HkdHelper32.exe    (x86 helper)
echo   dist\x86\hook32.dll
endlocal
