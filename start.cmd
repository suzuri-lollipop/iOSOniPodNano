@echo off
rem iOS on iPod nano (Beta) -- Windows launcher for the ./start CLI.
rem Uses the repo-local .venv automatically (start re-execs into it).
setlocal
cd /d "%~dp0"
set "PY="
if exist ".venv\Scripts\python.exe" set "PY=.venv\Scripts\python.exe"
if not defined PY (
  where py >nul 2>nul && set "PY=py -3"
)
if not defined PY (
  where python >nul 2>nul && set "PY=python"
)
if not defined PY (
  echo ERROR: Python 3.10+ not found. Install from https://www.python.org/downloads/
  exit /b 1
)
%PY% "%~dp0start" %*
set "RC=%ERRORLEVEL%"
if not "%1"=="" pause
endlocal & exit /b %RC%
