@echo off
setlocal
set "APPDIR=%~dp0"
if not exist "%APPDIR%.venv\Scripts\python.exe" (echo Run install-windows.cmd first. & pause & exit /b 1)
set "PYTHONPATH=%APPDIR%"
"%APPDIR%.venv\Scripts\python.exe" -m fsvng %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" pause
exit /b %RC%
