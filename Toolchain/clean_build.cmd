@echo off
REM Runs clean_build.py with the pinned build venv; arguments are passed to clean_build.py.
call "%~dp0install_build_tools.cmd" || exit /b 1
"%~dp0..\.tools\venv\Scripts\python.exe" "%~dp0clean_build.py" %*
