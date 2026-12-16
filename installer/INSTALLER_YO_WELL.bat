@echo off
title YO WELL 1.2 - installation
rem Installe YO WELL 1.2 (VST3 32 et 64 bits) dans les dossiers VST3 standards de Windows.
rem Cubase 5 (32 bits) lit : C:\Program Files (x86)\Common Files\VST3

rem --- Droits administrateur (Windows affiche une fenetre "Oui / Non") ---
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Demande des droits administrateur...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

cd /d "%~dp0"
set "LOG=%~dp0install_log.txt"
echo YO WELL 1.2 - installation du %date% %time% > "%LOG%"

set "SRC32=%~dp0dist\plugins\x86\YO WELL.vst3"
set "SRC64=%~dp0dist\plugins\x64\YO WELL.vst3"
set "DST32=%CommonProgramFiles(x86)%\VST3"
set "DST64=%CommonProgramW6432%\VST3"
set "DATA=%ProgramData%\Yo Well Audio\YO WELL\assets\i18n"

if not exist "%SRC32%" goto nobuild

rem --- 32 bits (Cubase 5) ---
if "%CommonProgramFiles(x86)%"=="" set "DST32=%CommonProgramFiles%\VST3"
if not exist "%DST32%" mkdir "%DST32%" >> "%LOG%" 2>&1
if exist "%DST32%\YO WELL.vst3\" rmdir /s /q "%DST32%\YO WELL.vst3" >> "%LOG%" 2>&1
copy /y "%SRC32%" "%DST32%\YO WELL.vst3" >> "%LOG%" 2>&1
if errorlevel 1 goto fail
echo OK 32 bits : %DST32%\YO WELL.vst3 >> "%LOG%"
echo [OK] Plugin 32 bits installe pour Cubase 5

rem --- 64 bits (logiciels recents) ---
if "%CommonProgramW6432%"=="" goto data
if not exist "%SRC64%" goto data
if not exist "%DST64%" mkdir "%DST64%" >> "%LOG%" 2>&1
if exist "%DST64%\YO WELL.vst3\" rmdir /s /q "%DST64%\YO WELL.vst3" >> "%LOG%" 2>&1
copy /y "%SRC64%" "%DST64%\YO WELL.vst3" >> "%LOG%" 2>&1
if errorlevel 1 goto fail
echo OK 64 bits : %DST64%\YO WELL.vst3 >> "%LOG%"
echo [OK] Plugin 64 bits installe

:data
rem --- Textes de l'interface (francais, anglais, arabe...) ---
if not exist "%DATA%" mkdir "%DATA%" >> "%LOG%" 2>&1
copy /y "%~dp0assets\i18n\*.json" "%DATA%\" >> "%LOG%" 2>&1
echo OK textes : %DATA% >> "%LOG%"

echo. >> "%LOG%"
dir "%DST32%" >> "%LOG%" 2>&1
dir "%DST64%" >> "%LOG%" 2>&1
echo INSTALLATION TERMINEE >> "%LOG%"
echo.
echo ===============================================
echo   YO WELL 1.2 est installe.
echo   Ouvre Cubase 5 : Inserts ^> Pitch Shift ^> YO WELL
echo ===============================================
echo.
pause
exit /b 0

:nobuild
echo Plugin introuvable : lance d'abord CONSTRUIRE_YO_WELL.bat >> "%LOG%"
echo Plugin introuvable : lance d'abord CONSTRUIRE_YO_WELL.bat
pause
exit /b 1

:fail
echo ECHEC de la copie (Cubase est peut-etre ouvert : ferme-le et relance) >> "%LOG%"
echo.
echo ECHEC de la copie. Si Cubase est ouvert, ferme-le puis relance ce fichier.
pause
exit /b 1
