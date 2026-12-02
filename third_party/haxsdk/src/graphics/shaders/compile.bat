@echo off
cd /d "%~dp0"
setlocal enabledelayedexpansion

:: ================= НАСТРОЙКИ =================
set "VS_FILE=vertex.hlsl"
set "VS_OUT=vertex.h"
set "VS_ENTRY=main"
set "VS_VAR=g_VertexShaderBytecode"

set "PS_FILE=pixel.hlsl"
set "PS_OUT=pixel.h"
set "PS_ENTRY=main"
set "PS_VAR=g_PixelShaderBytecode"
:: =============================================

set "FXC_PATH="
for /f "delims=" %%i in ('dir /b /ad /on "C:\Program Files (x86)\Windows Kits\10\bin\10.*" 2^>nul') do (
    if exist "C:\Program Files (x86)\Windows Kits\10\bin\%%i\x64\fxc.exe" (
        set "FXC_PATH=C:\Program Files (x86)\Windows Kits\10\bin\%%i\x64\fxc.exe"
    )
)

if "%FXC_PATH%"=="" (
    echo [ERROR] fxc.exe not found in Windows Kits!
    pause
    exit /b 1
)

echo Using: %FXC_PATH%
echo Working dir: %CD%
echo.

echo Compiling Vertex Shader...
"%FXC_PATH%" /nologo /T vs_5_0 /E %VS_ENTRY% /O3 /Qstrip_reflect /Qstrip_debug /Qstrip_priv /Fh "%VS_OUT%" /Vn %VS_VAR% "%VS_FILE%"
if %errorlevel% neq 0 (
    echo [ERROR] Vertex shader compilation failed!
    pause
    exit /b 1
)

echo Compiling Pixel Shader...
"%FXC_PATH%" /nologo /T ps_5_0 /E %PS_ENTRY% /O3 /Qstrip_reflect /Qstrip_debug /Qstrip_priv /Fh "%PS_OUT%" /Vn %PS_VAR% "%PS_FILE%"
if %errorlevel% neq 0 (
    echo [ERROR] Pixel shader compilation failed!
    pause
    exit /b 1
)

echo.
echo [SUCCESS] Shaders compiled to %VS_OUT% and %PS_OUT%
pause
