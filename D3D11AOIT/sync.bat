@echo off
setlocal

set "SOURCE=\\192.168.11.100\Public\8tb\project\d3d_playground\D3D11AOIT"
set "DEST=%~dp0."

robocopy "%SOURCE%" "%DEST%" /E /MT:8 /R:1 /W:1 ^
    /XD .git .vs build out bin obj ^
    /XF "%~nx0"

if %ERRORLEVEL% GEQ 8 exit /b 1
exit /b 0
