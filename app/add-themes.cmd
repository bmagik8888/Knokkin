@echo off
rem Adds the theme streets to the plugin. See THEMES.md.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\add-themes.ps1" %*
if errorlevel 1 pause
