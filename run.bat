@echo off
rem ============================================
rem  run.bat —— 启动服务器（默认 8080 端口）
rem  用法：双击；或命令行 run.bat 8081 换端口
rem ============================================
cd /d "%~dp0"

if not exist grade_server.exe (
    echo 还没有编译，请先双击 build.bat
    pause
    exit /b 1
)

grade_server.exe %1
pause
