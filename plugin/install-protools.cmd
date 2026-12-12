@echo off
rem Copies KNOKKIN.aaxplugin into the folder Pro Tools scans (C:\Program Files\Common Files\Avid\Audio\Plug-Ins).
net session >nul 2>&1
if %errorlevel% neq 0 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
set "DEST=%CommonProgramFiles%\Avid\Audio\Plug-Ins"
if not exist "%DEST%" mkdir "%DEST%"
if exist "%DEST%\KNOKKIN.aaxplugin" rmdir /s /q "%DEST%\KNOKKIN.aaxplugin"
xcopy /E /I /Y "%~dp0KNOKKIN.aaxplugin" "%DEST%\KNOKKIN.aaxplugin" >nul
if errorlevel 1 ( echo Copy failed. & pause & exit /b 1 )
echo KNOKKIN is installed for Pro Tools: open Pro Tools, make an Instrument track and pick KNOKKIN (EightFold Audio).
pause
