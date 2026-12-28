@echo off
setlocal

where powershell.exe >nul 2>&1
if errorlevel 1 (
    echo ERROR: powershell.exe nao foi encontrado no PATH.
    echo Instale ou habilite o Windows PowerShell e tente novamente.
    exit /b 1
)

set "CALLER_DIR=%CD%"
if "%CALLER_DIR:~-1%"=="\" set "CALLER_DIR=%CALLER_DIR%."

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build-dll.ps1" -OutDir "%CALLER_DIR%" %*
exit /b %ERRORLEVEL%
