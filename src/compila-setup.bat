@echo off
rem Compila il programma e poi l'installer: dist\SyndicateModManager-Setup.exe e dist\SyndicateModManager.exe
rem "compila-setup.bat senza-mod" crea un installer senza le mod incluse
cd /d "%~dp0"
where cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
call "%~dp0compila.bat" || exit /b 1
set T=%TEMP%\smm_setup
if not exist "%T%" mkdir "%T%"
if not exist ..\dist mkdir ..\dist
cl /nologo /utf-8 /DUNICODE /D_UNICODE /O2 /MT /W4 /wd4702 /wd4127 /wd4706 /Fo"%T%\\" /Fe:"%T%\impacca.exe" impacca.c motore.c cabinet.lib bcrypt.lib advapi32.lib user32.lib || exit /b 1
"%T%\impacca.exe" "%T%\pacco.bin" .. %1 || exit /b 1
rc /nologo /i "%T%" /d PACCO="pacco.bin" /fo "%T%\setup.res" setup.rc || exit /b 1
cl /nologo /utf-8 /DUNICODE /D_UNICODE /O2 /MT /W4 /wd4702 /wd4127 /wd4706 /Fo"%T%\\" /Fe:"%T%\setup.exe" setup.c motore.c "%T%\setup.res" cabinet.lib bcrypt.lib advapi32.lib user32.lib gdi32.lib msimg32.lib ole32.lib uuid.lib shell32.lib comdlg32.lib windowscodecs.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:app.manifest || exit /b 1
copy /y "%T%\setup.exe" ..\dist\SyndicateModManager-Setup.exe >nul
copy /y "..\Syndicate Mod Manager.exe" ..\dist\SyndicateModManager.exe >nul && echo SETUP OK
