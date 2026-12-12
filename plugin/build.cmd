@echo off
rem Builds the KNOKKIN plug-in on Windows (VST3 + standalone). Needs Visual Studio Build Tools (C++) and CMake.
cd /d "%~dp0"
if not exist JUCE\CMakeLists.txt git clone --depth 1 --branch 8.0.12 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -G "Visual Studio 18 2026" -A x64 || exit /b 1
cmake --build build --config Release --target KNOKKIN_VST3 KNOKKIN_Standalone KnokkinTest --parallel || exit /b 1
build\KnokkinTest_artefacts\Release\KnokkinTest.exe --host "%~dp0build\KNOKKIN_artefacts\Release\VST3\KNOKKIN.vst3"
echo The plug-in is in build\KNOKKIN_artefacts\Release\VST3\KNOKKIN.vst3
