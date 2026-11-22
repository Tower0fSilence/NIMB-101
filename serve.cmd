@echo off
rem Serve the NIMB-101 browser emulator on http://localhost:8000/
setlocal
set "PY=C:\Users\User\AppData\Local\Programs\Python\Python312\python.exe"
set "EMU=%~dp0app\build\emu"
if not exist "%EMU%\index.html" (
  echo No emulator build. Run build-web.cmd first. 1>&2
  exit /b 2
)
start "" http://localhost:8000/
"%PY%" -m http.server 8000 -d "%EMU%"
