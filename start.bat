@echo off
setlocal
cd /d "%~dp0"

set "PATH=C:\msys64\ucrt64\bin;%PATH%"

if not exist "bin\chat_server.exe" (
    echo Server executable not found.
    echo Please run build.bat first.
    pause
    exit /b 1
)

start "Chat Server" "%~dp0bin\chat_server.exe"

timeout /t 2 /nobreak >nul

start "" "%~dp0frontend\index.html"