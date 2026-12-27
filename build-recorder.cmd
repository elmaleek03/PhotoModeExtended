@echo off
setlocal
cd /d "%~dp0"
if not defined VISE set "VISE=%TEMP%\opencode\photo-vise"
if not defined GAME set "GAME=D:\scarlett\game_scarlett_master.exe"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
if not exist native-build\recorder mkdir native-build\recorder
cl /nologo /std:c++20 /EHsc /O2 /MT /W4 /I"%VISE%\sdk\include" /LD native-recorder.cpp /Fonative-build\recorder\ /link /OUT:native-build\recorder\PhotoModeRecorder.asi /IMPLIB:native-build\recorder\r.lib || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /MT /W4 /I"%VISE%\sdk\include" native-recorder-test.cpp /Fonative-build\recorder\ /Fenative-build\recorder\test.exe /link /BASE:0x300000000 || exit /b 1
native-build\recorder\test.exe "%GAME%" native-build\recorder\PhotoModeRecorder.asi || exit /b 1
