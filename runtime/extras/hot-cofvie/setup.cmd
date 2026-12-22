@echo off
rem Hot CofVIe setup: double-click to check, make the scene data, build and install (see setup.py).
rem "setup.cmd launch" starts the game; any other arguments go to setup.py ("full" is taken and does the same as
rem none: one build for everyone, the animation library included).
cd /d "%~dp0"
rem One Python, chosen once: the py launcher, else a python.exe that really runs (on Windows "python" can be the
rem Microsoft Store's placeholder, which only prints "Python was not found").
set "HCPY="
where py >nul 2>nul && py -3 -c "import sys" >nul 2>nul && set "HCPY=py -3"
if not defined HCPY python -c "import sys" >nul 2>nul && set "HCPY=python"
if not defined HCPY (
  echo Python 3.12 or newer is needed: https://www.python.org/downloads/
  echo When you install it, tick "Add python.exe to PATH". Then run setup.cmd again.
  pause
  exit /b 1
)
%HCPY% setup.py %*
set "HCRC=%ERRORLEVEL%"
if "%~1"=="" pause
if /i "%~1"=="full" pause
exit /b %HCRC%
