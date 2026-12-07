@echo off
setlocal
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\core\menu_cli.ps1" -RootDir "%ROOT%"
if errorlevel 1 (
    echo.
    echo [AetherFork] O launcher encerrou com erro.
    pause
)
