@echo off
setlocal
cd /d "%~dp0"
if not exist ".venv\Scripts\python.exe" (echo Run install-windows.cmd first. & exit /b 1)
".venv\Scripts\python.exe" -m pip install "pyinstaller>=6,<7" || exit /b 1
".venv\Scripts\python.exe" -m PyInstaller --noconfirm --clean --onedir --name FSV-NG --collect-submodules glcontext --hidden-import PyQt6.QtMultimediaWidgets --hidden-import PyQt6.QtOpenGLWidgets windows_entry.py || exit /b 1
copy /y LICENSE "dist\FSV-NG\LICENSE" >nul
copy /y THIRD_PARTY.md "dist\FSV-NG\THIRD_PARTY.md" >nul
echo Built locally: dist\FSV-NG\FSV-NG.exe
echo For personal use; do not redistribute bundled binaries without satisfying dependency license obligations.
