@echo off
rem Builds KNOKKIN for Pro Tools (AAX) on Windows, plus the VST3. Needs the AAX SDK (see PRO-TOOLS.md):
rem   build-aax.cmd "C:\path\to\aax-sdk"
rem To sign it for Pro Tools, set PACE_ACCOUNT, PACE_WCGUID and PACE_SIGN_ID first (PACE's wraptool installed).
cd /d "%~dp0"
if "%~1"=="" ( if not exist ThirdParty\aax-sdk\Interfaces\AAX.h ( echo Give the AAX SDK folder: build-aax.cmd "C:\path\to\aax-sdk" & exit /b 1 ) )
if not "%~1"=="" set "AAX_SDK_PATH=%~1"
if not exist JUCE\CMakeLists.txt git clone --depth 1 --branch 8.0.12 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -G "Visual Studio 18 2026" -A x64 -DAAX_SDK_PATH="%AAX_SDK_PATH%" || exit /b 1
cmake --build build --config Release --target KNOKKIN_AAX KNOKKIN_VST3 --parallel || exit /b 1
echo The Pro Tools plug-in is in build\KNOKKIN_artefacts\Release\AAX\KNOKKIN.aaxplugin
