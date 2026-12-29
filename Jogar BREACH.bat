@echo off
setlocal
set "BREACH_ENGINE=D:\Epicgames\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%BREACH_ENGINE%" (
    echo Unreal Engine 5.9 nao encontrado em "%BREACH_ENGINE%".
    pause
    exit /b 1
)
start "" "%BREACH_ENGINE%" "%~dp0Breach.uproject" -game -windowed -ResX=1280 -ResY=720
