@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\quick-install.ps1" %*
exit /b %ERRORLEVEL%
