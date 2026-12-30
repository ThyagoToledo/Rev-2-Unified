@echo off
setlocal
where powershell >nul 2>nul
if errorlevel 1 goto nopowershell
if not exist "%~dp0collect-logs.ps1" goto noscript
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0collect-logs.ps1"
goto end
:nopowershell
echo ERROR: Windows PowerShell was not found.
goto end
:noscript
echo ERROR: collect-logs.ps1 is missing next to this file. Install the mod again.
:end
pause
