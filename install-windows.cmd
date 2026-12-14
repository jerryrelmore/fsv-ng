@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>nul || (echo Install 64-bit Python 3.12 from python.org, including the Python Launcher. & pause & exit /b 1)
if not exist ".venv\Scripts\python.exe" (
    py -3.12 -m venv .venv || goto fail
)
".venv\Scripts\python.exe" -m pip install -r requirements-windows.txt || goto fail
".venv\Scripts\python.exe" -m fsvng --version || goto fail
echo.
echo Installation complete. Double-click run-windows.cmd to launch.
pause
exit /b 0
:fail
echo Installation failed. See the error above.
pause
exit /b 1
