@echo off
cd /d "%~dp0"
"DovRuntime.exe" "examples\SkyPilot\Assets\Scenes\Main.dovscene"
if errorlevel 1 pause
