@echo off
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
  echo Python 3 launcher was not found. Install Python 3 first.
  pause
  exit /b 1
)
py -3 -c "import serial" >nul 2>nul
if errorlevel 1 (
  py -3 -m pip install pyserial==3.5
  if errorlevel 1 exit /b 1
)
py -3 tools\sd_update.py
set "result=%errorlevel%"
pause
exit /b %result%
