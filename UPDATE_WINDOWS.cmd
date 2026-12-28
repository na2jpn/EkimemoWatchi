@echo off
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
  echo Python 3 launcher was not found. Install Python 3 first.
  pause
  exit /b 1
)
py -3 -m esptool version >nul 2>nul
if errorlevel 1 (
  py -3 -m pip install esptool==4.9.0
  if errorlevel 1 exit /b 1
)
py -3 tools\flash.py --update --with-sd
set "result=%errorlevel%"
pause
exit /b %result%
