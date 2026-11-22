@echo off
rem NIMB-101: build the offline WAV renderer into app\build\emu\render.
rem Run build-web.cmd first; this page is copied into the served emulator tree.
setlocal
set "ROOT=%~dp0"
set "EMSDK=C:\Users\User\fm1\emsdk"
set "OUT=%ROOT%app\build\emu\render"

if not exist "%EMSDK%\emsdk_env.bat" (
  echo emsdk not found at %EMSDK% 1>&2
  exit /b 2
)
call "%EMSDK%\emsdk_env.bat" >nul 2>&1

if not exist "%OUT%" mkdir "%OUT%"

rem The renderer compiles engine.c itself, with the same no-FMA flag as the
rem firmware. PLAT_HOST makes PLAT_POOL a normal static array on this machine.
emcc -O2 -ffp-contract=off -std=gnu99 -w -DPLAT_HOST ^
  -I"%ROOT%..\fm1-base\include" -I"%ROOT%app\engine" ^
  "%ROOT%app\engine\engine.c" "%ROOT%app\render\render.c" ^
  -o "%OUT%\render_wasm.js" ^
  -s MODULARIZE=1 -s EXPORT_ES6=1 -s ENVIRONMENT=web -s ALLOW_MEMORY_GROWTH=1 ^
  -s EXPORTED_RUNTIME_METHODS=cwrap,HEAP32
if errorlevel 1 exit /b %errorlevel%

copy /Y "%ROOT%app\web\render\render.html" "%OUT%\render.html" >nul
copy /Y "%ROOT%app\web\render\render_page.js" "%OUT%\render_page.js" >nul
echo.
echo Built: %OUT%\render.html
exit /b 0
