@echo off
title YO WELL 1.3.2 - Inno Setup et installateur
rem 1) installe Inno Setup 6.7.4 si besoin  2) cree dist\YoWell_VocalStudio_v1.3.2_Setup.exe
rem 3) installe YO WELL 1.3.2 avec cet installateur (VST3 32 + 64 bits, application autonome)

net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Demande des droits administrateur...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

cd /d "%~dp0"
set "LOG=%~dp0finaliser_log.txt"
echo YO WELL 1.3.2 - finalisation du %date% %time% > "%LOG%"

call :findiscc
if defined ISCC goto compile

echo Installation de Inno Setup 6.7.4 (1 minute)...
echo Installation de Inno Setup 6.7.4 >> "%LOG%"
if not exist "%~dp0..\_outils\innosetup-6.7.4.exe" goto noinno
start "" /wait "%~dp0..\_outils\innosetup-6.7.4.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS /SP-
echo Inno Setup : code %errorlevel% >> "%LOG%"
call :findiscc
if not defined ISCC goto noiscc

:compile
echo ISCC : %ISCC% >> "%LOG%"
echo Creation de l'installateur YO WELL...
"%ISCC%" "%~dp0installer\yowell.iss" >> "%LOG%" 2>&1
if errorlevel 1 goto failiscc
set "SETUP=%~dp0dist\YoWell_VocalStudio_v1.3.2_Setup.exe"
if not exist "%SETUP%" goto failiscc
echo INSTALLATEUR CREE : %SETUP% >> "%LOG%"
echo [OK] Installateur cree : dist\YoWell_VocalStudio_v1.3.2_Setup.exe

echo Installation de YO WELL 1.3.2...
rem /NOCLOSEAPPLICATIONS : ne ferme jamais Cubase tout seul (un fichier en cours d'utilisation est remplace au redemarrage)
start "" /wait "%SETUP%" /SILENT /SUPPRESSMSGBOXES /NORESTART /NOCLOSEAPPLICATIONS /LANG=fr /LOG="%~dp0setup_log.txt"
echo Installation : code %errorlevel% >> "%LOG%"
if errorlevel 1 goto failsetup

echo. >> "%LOG%"
dir "%CommonProgramFiles(x86)%\VST3" >> "%LOG%" 2>&1
dir "%CommonProgramW6432%\VST3" >> "%LOG%" 2>&1
dir "%ProgramFiles%\Yo Well Audio\YO WELL" >> "%LOG%" 2>&1
echo FINALISATION TERMINEE >> "%LOG%"
echo.
echo ===============================================
echo   YO WELL 1.3.2 est installe (installateur officiel).
echo   Desinstallation : Parametres ^> Applications ^> YO WELL
echo ===============================================
echo.
pause
exit /b 0

:findiscc
set "ISCC="
if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if exist "%LocalAppData%\Programs\Inno Setup 6\ISCC.exe" set "ISCC=%LocalAppData%\Programs\Inno Setup 6\ISCC.exe"
exit /b 0

:noinno
echo ECHEC : innosetup-6.7.4.exe introuvable dans D:\YO WELL TUNE\_outils >> "%LOG%"
echo ECHEC : innosetup-6.7.4.exe introuvable
pause
exit /b 1

:noiscc
echo ECHEC : Inno Setup ne s'est pas installe (ISCC.exe introuvable) >> "%LOG%"
echo ECHEC : Inno Setup ne s'est pas installe
pause
exit /b 1

:failiscc
echo ECHEC de la creation de l'installateur >> "%LOG%"
echo ECHEC de la creation de l'installateur (voir finaliser_log.txt)
pause
exit /b 1

:failsetup
echo ECHEC de l'installation (voir setup_log.txt) >> "%LOG%"
echo ECHEC de l'installation (voir setup_log.txt)
pause
exit /b 1
