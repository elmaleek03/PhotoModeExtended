@echo off
setlocal
cd /d "%~dp0"
if not defined VH set "VH=%TEMP%\opencode\vhsdk"
if not defined VHR set "VHR=%TEMP%\opencode\photo-vh-runtime"
if not exist "%VH%\SDK\lib\ViceHook.lib" exit /b 1
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
if not exist package\mods mkdir package\mods
cl /nologo /std:c++17 /EHsc /O2 /MT /W4 /I"%VH%\SDK\inc" /LD photo.cpp "%VH%\SDK\lib\ViceHook.lib" user32.lib /link /OUT:package\mods\ZPhotoModeExtended.dll || exit /b 1
cl /nologo /std:c++17 /EHsc /MT /W4 /I"%VH%\SDK\inc" /I"%VHR%\src" tests.cpp || exit /b 1
tests.exe || exit /b 1
copy /y "%VHR%\out\Release\ViceHook.dll" package\mods\ >nul || exit /b 1
copy /y vicehook-photo.patch package\ >nul || exit /b 1
for %%i in (NOTICE.md LICENSE) do copy /y "%VH%\%%i" package\ViceHook-%%i >nul || exit /b 1
copy /y "%VH%\templates\cpp\SDK\LICENSE-nativedb" package\ >nul || exit /b 1
copy /y VICEHOOK.md package\README.md >nul || exit /b 1
powershell -NoProfile -Command "Compress-Archive -Path package\* -DestinationPath PhotoModeExtended-menu-win64.zip -Force -ErrorAction Stop"
