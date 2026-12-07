@echo off
rem Serve the NIMB-101 site on http://localhost:8000/ (falls back to the bare
rem emulator build when no site has been generated yet).
setlocal
set "PY=C:\Users\User\AppData\Local\Programs\Python\Python312\python.exe"
set "EMU=%~dp0app\build\emu"
set "SITE=%~dp0site"
if exist "%SITE%\index.html" set "EMU=%SITE%"
if not exist "%EMU%\index.html" (
  echo No emulator or site build. Run build-web.cmd, or build-site.cmd for the full site. 1>&2
  exit /b 2
)
start "" http://localhost:8000/
"%PY%" -m http.server 8000 -d "%EMU%"
