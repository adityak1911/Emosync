@echo off
rem Double-click to upload and test stage 1. The port is found automatically.
rem Other uses: flash-robot.cmd 2        (stage 2)
rem             flash-robot.cmd 1 COM5   (a chosen port)
setlocal
set "STAGE=%~1"
if "%STAGE%"=="" set "STAGE=1"
set "PORT=%~2"
if "%PORT%"=="" set "PORT=auto"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0flash-robot.ps1" -Stage %STAGE% -Port %PORT%
echo.
echo The log is in the logs folder.
pause
