@echo off
rem SPDX-License-Identifier: Apache-2.0
setlocal
cd /d "%~dp0" || exit /b 1
set "PYTHONUTF8=1"
set "PYTHONNOUSERSITE=1"
set "PYTHONPATH="
set "PYTHONHOME="
set "ENV=%LOCALAPPDATA%\LX Device Kit\pc-0.6.0"
if exist "%ENV%\ready.txt" if exist "%ENV%\Scripts\python.exe" goto run
py -3.12 -V || goto missing
echo This creates a local Python environment and downloads packages from PyPI.
echo No Bluetooth access or microphone capture until you choose it in the app.
choice /C YN /N /M "Install now? [Y/N] "
if not errorlevel 1 exit /b 1
if errorlevel 2 exit /b 0
py -3.12 -m venv "%ENV%" || goto error
"%ENV%\Scripts\python.exe" -m pip install --only-binary=:all: -r reference\python\windows.txt || goto error
echo installed>"%ENV%\ready.txt"
:run
set "LANGFLAG="
if /I "%~1"=="--en" set "LANGFLAG=--en"
"%ENV%\Scripts\python.exe" -B reference\python\pc.py %LANGFLAG%
if errorlevel 1 goto error
exit /b 0
:missing
echo Install Python 3.12 x64 with the launcher and Tk. Read docs\START.en.md or docs\START.md.
:error
echo Could not start. Check Python, the kit folder and your connection.
pause
exit /b 1
