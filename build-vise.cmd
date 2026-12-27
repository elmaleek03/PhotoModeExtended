@echo off
setlocal
cd /d "%~dp0"
if not defined VH set "VH=%TEMP%\opencode\vhsdk"
if not defined VISE set "VISE=%TEMP%\opencode\photo-vise"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
if not exist vise-package\plugins mkdir vise-package\plugins
findstr /V /C:"nativecaller.h" "%VH%\SDK\inc\natives.h" > vise_wrappers.h || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /MT /W4 /DPHOTO_VISE /I. /I"%VISE%\sdk\include" /I"%VH%\SDK\inc" /LD photo.cpp window_capture.cpp user32.lib gdi32.lib gdiplus.lib /link /OUT:vise-package\plugins\PhotoModeExtended.asi /IMPLIB:vise-plugin.lib || exit /b 1
cl /nologo /std:c++17 /EHsc /MT /W4 /I"%VISE%\sdk\include" vise-test.cpp || exit /b 1
vise-test.exe || exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /I. /I"%VISE%\sdk\include" /I"%VH%\SDK\inc" freecam-test.cpp window_capture.obj user32.lib gdi32.lib gdiplus.lib || exit /b 1
freecam-test.exe || exit /b 1
copy /y "%VISE%\LICENSE" vise-package\VISE-LICENSE >nul || exit /b 1
copy /y "%VH%\LICENSE" vise-package\ViceHook-LICENSE >nul || exit /b 1
copy /y "%VH%\templates\cpp\SDK\LICENSE-nativedb" vise-package\ >nul || exit /b 1
copy /y VISE.md vise-package\README.md >nul || exit /b 1
powershell -NoProfile -Command "Compress-Archive -Path vise-package\* -DestinationPath PhotoModeExtended-VISE-0.4.1.zip -Force -ErrorAction Stop"
