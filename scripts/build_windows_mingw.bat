@echo off
REM ============================================================
REM  Windows 构建脚本（MinGW + Qt6）
REM  前置条件：
REM   1. 已安装 MinGW-w64 并加入 PATH
REM   2. 已安装 Qt6 MinGW 版本
REM ============================================================
setlocal
cd /d %~dp0..

if not exist build mkdir build

cmake -S . -B build -G "MinGW Makefiles"
if errorlevel 1 goto :error

cmake --build build -j4
if errorlevel 1 goto :error

echo.
echo 构建完成，产物： build\weiya.exe
echo 打包依赖： windeployqt --release build\weiya.exe
endlocal
exit /b 0

:error
echo 构建失败，请检查 MinGW / Qt6 环境是否就绪。
endlocal
exit /b 1
