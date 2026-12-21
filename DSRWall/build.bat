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
cmake -S . -B build -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5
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

for %%F in (dist\DSRWall.exe) do set "EXE_BYTES=%%~zF"
set /a "EXE_MB_INT=EXE_BYTES / 1048576"
set /a "EXE_KB=EXE_BYTES / 1024"
echo.
echo [SUCCESS] Built single standalone executable:
echo   - dist\DSRWall.exe (!EXE_KB! KB / !EXE_BYTES! bytes)
if !EXE_BYTES! GTR 10485760 (
    echo [ERROR] DSRWall.exe exceeded the 10 MB size limit!
    exit /b 1
)
echo [OK] Verified strictly under 10 MB download limit.
echo.
endlocal
