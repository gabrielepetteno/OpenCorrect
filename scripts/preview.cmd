@echo off
setlocal
set "panel=%~dp0..\build\panel\OpenCorrect.Settings.exe"
if not exist "%panel%" (
    echo Prima compila OpenCorrect come descritto in README.it.md.
    exit /b 1
)
start "" "%panel%" --white-preview
