@echo off
chcp 65001 >nul
setlocal
set "VYMI_EXE=%~dp0target\release\VymiOS.exe"
if not exist "%VYMI_EXE%" (
    cargo build --release --bin VymiOS --manifest-path "%~dp0Cargo.toml"
    if errorlevel 1 exit /b 1
)
"%VYMI_EXE%" %*
