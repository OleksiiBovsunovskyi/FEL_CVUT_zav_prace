@echo off
REM Fetches the pinned build tools, then runs build_app.py with them; arguments are passed to build_app.py.
REM
REM   build_app.cmd                     debug
REM   build_app.cmd --release           release
REM   build_app.cmd --no-editor         host without the editor UI; combines with --release
REM   build_app.cmd --target shaders    one CMake target

call "%~dp0install_build_tools.cmd" || exit /b 1
"%~dp0..\.tools\venv\Scripts\python.exe" "%~dp0build_app.py" %*
