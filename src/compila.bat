@echo off
rem Compila "Syndicate Mod Manager.exe" con i Build Tools di Visual Studio 2022
cd /d "%~dp0"
where cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set T=%TEMP%\smm_build%SMM_TAG%
if not exist "%T%" mkdir "%T%"
rc /nologo /fo "%T%\risorse.res" risorse.rc || exit /b 1
cl /nologo /utf-8 /DUNICODE /D_UNICODE /O2 /MT /W4 /wd4702 /wd4127 /wd4706 /Fo"%T%\\" /Fe:"%T%\smm.exe" main.c motore.c aggiorna.c "%T%\risorse.res" bcrypt.lib advapi32.lib user32.lib gdi32.lib msimg32.lib ole32.lib uuid.lib shell32.lib comdlg32.lib windowscodecs.lib winhttp.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:app.manifest || exit /b 1
if "%~1"=="" (copy /y "%T%\smm.exe" "..\Syndicate Mod Manager.exe" >nul && echo OK) else (copy /y "%T%\smm.exe" "%~1" >nul && echo OK)
