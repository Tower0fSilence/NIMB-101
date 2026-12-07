@echo off
rem NIMB-101: build the site (landing, installer, backup, companion, manual,
rem emulator, cheat sheet) into site/. With a release package in app\build
rem (build.py --release) the one-click web installer is included.
setlocal
set "ROOT=%~dp0"
set "PY=C:\Users\User\AppData\Local\Programs\Python\Python312\python.exe"

call "%ROOT%build-web.cmd"
if errorlevel 1 exit /b %errorlevel%

"%PY%" "%ROOT%tools\make_site.py" %*
if errorlevel 1 exit /b %errorlevel%
echo.
echo Built: %ROOT%site\index.html
echo Serve it with: "%PY%" -m http.server 8000 -d "%ROOT%site"
exit /b 0
