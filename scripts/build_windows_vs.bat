@echo off
REM ============================================================
REM  Windows 构建脚本（Visual Studio 2022 + Qt6）
REM  前置条件：
REM   1. 已安装 Visual Studio 2022（含 C++ 桌面开发）
REM   2. 已安装 Qt6，且包含对应 MSVC 组件
REM   3. 可在 Qt Creator 中直接打开本工程的 CMakeLists.txt
REM ============================================================
setlocal
cd /d %~dp0..

if not exist build mkdir build

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :error

cmake --build build --config Release
if errorlevel 1 goto :error

echo.
echo 构建完成，产物： build\Release\weiya.exe
echo 打包依赖： windeployqt --release build\Release\weiya.exe
endlocal
exit /b 0

:error
echo 构建失败，请检查 Qt6 / VS 环境是否就绪。
endlocal
exit /b 1
