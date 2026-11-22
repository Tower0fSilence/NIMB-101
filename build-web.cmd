@echo off
rem NIMB-101: rebuild the browser emulator with the pinned Emscripten SDK.
rem The --web build uses the host simulator compiled to WebAssembly; no JieLi toolchain is needed.
setlocal
set "ROOT=%~dp0"
set "EMSDK=C:\Users\User\fm1\emsdk"
set "PY=C:\Users\User\AppData\Local\Programs\Python\Python312\python.exe"

rem The stock Pillow wheels on Windows have no raqm/FriBiDi. The pixel font set
rem avoids OpenType shaping, so the generator runs without those libraries.
set "X0X_FONTSET=terminus"

if not exist "%EMSDK%\emsdk_env.bat" (
  echo emsdk not found at %EMSDK% 1>&2
  exit /b 2
)
call "%EMSDK%\emsdk_env.bat" >nul 2>&1

"%PY%" "%ROOT%..\fm1-base\tools\build.py" "%ROOT%app" --web %*
if errorlevel 1 exit /b %errorlevel%

rem The page asks for ../fonts/fonts.css; when only the emu directory is served
rem that resolves to /fonts/, so put the platform's fonts beside the page.
if exist "%ROOT%..\fm1-base\web\fonts" (
  xcopy /E /I /Y /Q "%ROOT%..\fm1-base\web\fonts" "%ROOT%app\build\emu\fonts" >nul
)

rem The generated screen-reader word list is asked for at /words/<hash>.json.
if exist "%ROOT%app\web\words" (
  xcopy /E /I /Y /Q "%ROOT%app\web\words" "%ROOT%app\build\emu\words" >nul
)
echo.
echo Built: %ROOT%app\build\emu\index.html
exit /b 0
