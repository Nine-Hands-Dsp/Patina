@echo off
rem PATINA (NINE HANDS | DSP) - compilation locale sous Windows
rem Prerequis : Visual Studio 2022 (charge de travail "Developpement Desktop en C++"), CMake 3.22+, Git
rem JUCE 8.0.15 est telecharge automatiquement au premier lancement (connexion Internet necessaire une fois).
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto err
cmake --build build --config Release --parallel
if errorlevel 1 goto err
echo.
echo Done : build\Patina_artefacts\Release\VST3\Patina.vst3
echo Copiez Patina.vst3 dans C:\Program Files\Common Files\VST3
pause
exit /b 0
:err
echo ECHEC de la compilation
pause
exit /b 1
