@echo off
REM ============================================================
REM  weiya one-click build script (Windows)
REM
REM  Usage:
REM    scripts\build.bat              Auto-detect VS / MinGW
REM    scripts\build.bat vs           Visual Studio 2022 (x64)
REM    scripts\build.bat mingw        MinGW-w64
REM
REM  Optional env:
REM    CMAKE_PREFIX_PATH  Qt6 install dir (with lib\cmake\Qt6)
REM ============================================================
setlocal EnableDelayedExpansion
cd /d %~dp0..

set "MODE=%~1"
if "%MODE%"=="" set "MODE=auto"

where cmake >nul 2>nul
if errorlevel 1 (
    echo [ERROR] cmake not found. Install CMake 3.16+ and add it to PATH.
    goto :fail
)

if /i "%MODE%"=="auto" (
    if defined VSINSTALLDIR (
        set "MODE=vs"
    ) else (
        where cl >nul 2>nul
        if not errorlevel 1 (
            set "MODE=vs"
        ) else (
            where g++ >nul 2>nul
            if not errorlevel 1 (
                set "MODE=mingw"
            ) else (
                set "MODE=vs"
            )
        )
    )
)

if /i "%MODE%"=="vs" (
    set "GEN=Visual Studio 17 2022"
    set "ARCH=-A x64"
    set "EXE=build\Release\weiya.exe"
) else if /i "%MODE%"=="mingw" (
    set "GEN=MinGW Makefiles"
    set "ARCH="
    set "EXE=build\weiya.exe"
) else (
    echo [ERROR] Unknown mode: %MODE% (use vs ^| mingw ^| auto).
    goto :fail
)

echo [INFO] Generator: !GEN!  Mode: !MODE!
if defined CMAKE_PREFIX_PATH echo [INFO] CMAKE_PREFIX_PATH=!CMAKE_PREFIX_PATH!

if exist build rmdir /s /q build

cmake -S . -B build -G "!GEN!" !ARCH!
if errorlevel 1 goto :fail

if /i "%MODE%"=="vs" (
    cmake --build build --config Release
) else (
    cmake --build build -j4
)
if errorlevel 1 goto :fail

if not exist "!EXE!" (
    echo [ERROR] Build finished but product not found: !EXE!
    goto :fail
)

echo.
echo [INFO] Build OK: !EXE!

where windeployqt >nul 2>nul
if errorlevel 1 (
    echo [WARN] windeployqt not in PATH, skip packaging.
    echo        Add Qt6 bin to PATH and rerun, or run manually:
    echo        windeployqt --release !EXE!
    endlocal
    exit /b 0
)

if exist dist\weiya rmdir /s /q dist\weiya
mkdir dist\weiya
copy /y "!EXE!" dist\weiya\ >nul
mkdir dist\weiya\config
copy /y config\junk-rules.json dist\weiya\config\ >nul
windeployqt --release --no-translations "dist\weiya\weiya.exe"
if errorlevel 1 goto :fail

echo.
echo [DONE] Portable build output: dist\weiya\
endlocal
exit /b 0

:fail
echo.
echo [ERROR] Build failed. Check Qt6 / compiler environment.
endlocal
exit /b 1
