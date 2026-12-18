@echo off
rem ============================================
rem  build.bat —— 一键编译（需要 gcc）
rem  用法：双击本文件，成功后生成 grade_server.exe
rem ============================================
cd /d "%~dp0"

set "CC=gcc"
if not "%GCC_PATH%"=="" set "CC=%GCC_PATH%"

echo 正在编译...
%CC% -O2 -Wall -Wextra -o grade_server.exe ^
    src\main.c src\http.c src\db.c src\api.c ^
    -lws2_32

if errorlevel 1 (
    echo.
    echo 编译失败：请确认已安装 MinGW / w64devkit，并且 gcc 在 PATH 中。
    echo 也可以设置环境变量 GCC_PATH 指向 gcc.exe 的完整路径。
    pause
    exit /b 1
)

echo.
echo 编译成功：grade_server.exe
echo 双击 run.bat 即可启动。
pause
