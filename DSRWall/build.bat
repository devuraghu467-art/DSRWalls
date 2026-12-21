@echo off
setlocal enabledelayedexpansion
echo ============================================================
echo   DSRWall Single-App Native C++20 Build (MSVC x64 Release)
echo ============================================================

where cl >nul 2>nul
if %ERRORLEVEL% NEQ 0 (
    echo [INFO] Locating Visual Studio Build Tools via vswhere...
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "!VSWHERE!" (
        echo [ERROR] vswhere.exe not found. Install Visual Studio 2022 Build Tools with C++ Desktop workload.
        exit /b 1
    )
    for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VS_PATH=%%i"
    )
    if "!VS_PATH!"=="" (
        echo [ERROR] MSVC x64 compiler tools not found.
        exit /b 1
    )
    call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat"
)

where cmake >nul 2>nul
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] CMake not found in PATH. Install CMake 3.20+ or Visual Studio CMake tools.
    exit /b 1
)

if not exist build mkdir build
cmake -S . -B build -A x64
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] CMake configure failed.
    exit /b 1
)

cmake --build build --config Release --parallel
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed.
    exit /b 1
)

if not exist dist mkdir dist
copy /Y build\Release\DSRWall.exe dist\DSRWall.exe >nul
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] DSRWall.exe output not found.
    exit /b 1
)

echo.
echo [SUCCESS] Built single standalone executable:
echo   - dist\DSRWall.exe
echo.
endlocal
