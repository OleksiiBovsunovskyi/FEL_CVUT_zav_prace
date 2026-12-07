@echo off
REM Runs run_app.py with the pinned build venv; arguments are passed to run_app.py.
call "%~dp0install_build_tools.cmd" || exit /b 1
"%~dp0..\.tools\venv\Scripts\python.exe" "%~dp0run_app.py" %*
