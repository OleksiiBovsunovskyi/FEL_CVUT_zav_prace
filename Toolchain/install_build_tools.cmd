@echo off
REM Fetches the pinned build tools into <repo>\.tools: uv, Python with the build venv, then every archive of toolchain.json.
REM Needs only Windows 10 1803+ (curl.exe, tar.exe, certutil). Already installed tools are skipped.

setlocal enabledelayedexpansion
set "HERE=%~dp0"
set "TOOLS=%HERE%..\.tools"
set "UV_VERSION=0.12.11"
set "UV_SHA256=e94225dea91e051472847bd6d146d7d66c4f54ffcd1f106678866a99580845f9"
set "PYTHON_VERSION=3.12.11"

set "UV_DIR=%TOOLS%\uv\%UV_VERSION%"
set "UV=%UV_DIR%\uv.exe"
set "VENV=%TOOLS%\venv"
set "VENV_PYTHON=%VENV%\Scripts\python.exe"
set "UV_PYTHON_INSTALL_DIR=%TOOLS%\python"
set "UV_CACHE_DIR=%TOOLS%\uv-cache"
set "UV_PYTHON_PREFERENCE=only-managed"
set "UV_NO_CONFIG=1"

if not exist "%UV%" (
  echo ==^> Installing uv %UV_VERSION% into %UV_DIR%
  if not exist "%UV_DIR%" mkdir "%UV_DIR%"
  set "UV_ZIP=%UV_DIR%\uv.zip"
  curl.exe -sSfL -o "!UV_ZIP!" "https://github.com/astral-sh/uv/releases/download/%UV_VERSION%/uv-x86_64-pc-windows-msvc.zip" || exit /b 1
  set "ACTUAL_SHA256="
  for /f "delims=" %%h in ('certutil -hashfile "!UV_ZIP!" SHA256 ^| findstr /v ":"') do set "ACTUAL_SHA256=%%h"
  if /i not "!ACTUAL_SHA256!"=="%UV_SHA256%" (
    echo uv download sha256 mismatch: expected %UV_SHA256%, got !ACTUAL_SHA256! 1>&2
    del "!UV_ZIP!"
    exit /b 1
  )
  "%SystemRoot%\System32\tar.exe" -xf "!UV_ZIP!" -C "%UV_DIR%" || exit /b 1
  del "!UV_ZIP!"
)

if not exist "%VENV_PYTHON%" (
  echo ==^> Creating the build venv with Python %PYTHON_VERSION% in %VENV%
  "%UV%" venv --quiet --python %PYTHON_VERSION% "%VENV%" || exit /b 1
)
"%UV%" pip install --quiet --python "%VENV_PYTHON%" -r "%HERE%requirements.txt" || exit /b 1

"%VENV_PYTHON%" "%HERE%fetch_build_tools.py"
