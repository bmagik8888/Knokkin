@echo off
rem Copies the KNOKKIN VST3 into the folder every Windows DAW scans (C:\Program Files\Common Files\VST3).
rem Windows asks for permission because that folder belongs to the system.
net session >nul 2>&1
if %errorlevel% neq 0 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
set "DEST=%CommonProgramFiles%\VST3"
if not exist "%DEST%" mkdir "%DEST%"
rem an older KNOKKIN (or "Knokkin") is replaced, not mixed with the new one
if exist "%DEST%\KNOKKIN.vst3" rmdir /s /q "%DEST%\KNOKKIN.vst3"
xcopy /E /I /Y "%~dp0KNOKKIN.vst3" "%DEST%\KNOKKIN.vst3" >nul
if errorlevel 1 ( echo Copy failed. & pause & exit /b 1 )
echo KNOKKIN is installed in %DEST%\KNOKKIN.vst3
echo Open your DAW and rescan plug-ins: it is under EightFold Audio, KNOKKIN (an instrument).
pause
