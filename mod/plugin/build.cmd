@echo off
rem Builds CarLink.asi. Does not touch the game. Usage: build.cmd [build folder], a short path is best.
setlocal
cd /d "%~dp0"
set "OUT=%~1"
if "%OUT%"=="" set "OUT=build"
cmake -S . -B "%OUT%" -G "Visual Studio 18 2026" -A x64 || exit /b 1
cmake --build "%OUT%" --config Release || exit /b 1
