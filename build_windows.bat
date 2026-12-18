@echo off
setlocal
cd /d "%~dp0"
echo %cd%| findstr /r "......................................................................................................................................................" >nul && echo Attention : chemin long, rapprochez le dossier de la racine du disque.
if exist build\_deps\juce-subbuild rmdir /s /q build\_deps\juce-subbuild
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :err
cmake --build build --config Release --target Hitchord_VST3 --parallel || goto :err
if not exist dist mkdir dist
xcopy /e /i /y build\Hitchord_artefacts\Release\VST3\Hitchord.vst3 dist\Hitchord.vst3 >nul
echo Termine : dist\Hitchord.vst3
if /i "%1"=="install" xcopy /e /i /y dist\Hitchord.vst3 "C:\Program Files\Common Files\VST3\Hitchord.vst3"
exit /b 0
:err
echo ECHEC de la compilation
exit /b 1
