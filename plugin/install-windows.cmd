@echo off
rem Copies the KNOKKIN VST3 into the folder every Windows DAW scans (C:\Program Files\Common Files\VST3).
rem Windows asks for permission because that folder belongs to the system.
net session >nul 2>&1
if %errorlevel% neq 0 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
set "DEST=%CommonProgramFiles%\VST3\KNOKKIN.vst3"
set "BIN=%DEST%\Contents\x86_64-win"
if not exist "%CommonProgramFiles%\VST3" mkdir "%CommonProgramFiles%\VST3"
rem leftovers from an earlier install that a DAW still had open
del /f /q "%BIN%\*.old" >nul 2>&1
rem an open DAW keeps the old plug-in file in use: it can't be deleted, but it can be moved aside, so the new one
rem goes in now and the DAW loads it the next time the plug-in is opened (or the DAW restarts)
if exist "%BIN%\KNOKKIN.vst3" ren "%BIN%\KNOKKIN.vst3" "KNOKKIN.vst3.%RANDOM%.old" >nul 2>&1
if exist "%BIN%\onnxruntime.dll" ren "%BIN%\onnxruntime.dll" "onnxruntime.dll.%RANDOM%.old" >nul 2>&1
xcopy /E /I /Y "%~dp0KNOKKIN.vst3" "%DEST%" >nul
if errorlevel 1 ( echo Copy failed. & pause & exit /b 1 )
echo KNOKKIN is installed in %DEST%
echo Open your DAW and rescan plug-ins: it is under EightFold Audio, KNOKKIN (an instrument).
echo If your DAW was open, close and reopen it (or the project) to load the new version.
pause
