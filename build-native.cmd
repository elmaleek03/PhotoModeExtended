@echo off
setlocal
cd /d "%~dp0"
if not defined VISE set "VISE=%TEMP%\opencode\photo-vise"
if not defined GAME set "GAME=D:\scarlett\game_scarlett_master.exe"
if not exist "%VISE%\sdk\include\vise.h" echo Set VISE to a VISE source checkout & exit /b 1
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
if not exist native-package\plugins mkdir native-package\plugins
if not exist native-build mkdir native-build
rem The plugin and its test do not depend on each other, so they compile at the same time.
del /q native-package\plugins\PhotoModeExtended.asi native-build\native-test.exe 2>nul
del /q native-build\test-built.txt native-build\hires-built.txt native-build\hires-passed.txt native-build\hires-test.exe 2>nul
cl /nologo /std:c++20 /EHsc /O2 /arch:AVX2 /fp:fast /MT /W4 /c test-scene.cpp /Fonative-build\ || exit /b 1
start /b "" cmd /c "cl /nologo /std:c++20 /EHsc /O2 /MT /W4 /I"%VISE%\sdk\include" native-test.cpp native-build\test-scene.obj /Fonative-build\ /Fenative-build\native-test.exe /link /BASE:0x300000000 >native-build\test-build.txt 2>&1 & echo done>native-build\test-built.txt"
start /b "" cmd /c "cl /nologo /std:c++20 /EHsc /O2 /MT /W4 hires-test.cpp native-build\test-scene.obj /Fonative-build\ /Fenative-build\hires-test.exe >native-build\hires-build.txt 2>&1 & (native-build\hires-test.exe >native-build\hires-out.txt 2>&1 && echo passed>native-build\hires-passed.txt) & echo done>native-build\hires-built.txt"
cl /nologo /std:c++20 /EHsc /O2 /MT /W4 /I"%VISE%\sdk\include" /LD native_photo.cpp /Fonative-build\ /link /OUT:native-package\plugins\PhotoModeExtended.asi /IMPLIB:native-build\native_photo.lib || exit /b 1
:wait
if not exist native-build\test-built.txt (ping -n 2 127.0.0.1 >nul & goto wait)
if not exist native-build\hires-built.txt (ping -n 2 127.0.0.1 >nul & goto wait)
type native-build\test-build.txt
type native-build\hires-build.txt
type native-build\hires-out.txt
if not exist native-build\hires-passed.txt exit /b 1
if not exist native-build\native-test.exe exit /b 1
rem GitHub sets this: the rest needs the game.
if defined COMPILE_ONLY echo Compiled only, not tested against the game & exit /b 0
del /q native-package\plugins\PhotoModeExtended.dat 2>nul
rem The slow parts run beside the rest, each with its own copy of the plugin and settings.
for %%p in (photo menu) do (
  if not exist native-build\part-%%p mkdir native-build\part-%%p
  del /q native-build\part-%%p\*.* 2>nul
  copy /y native-package\plugins\PhotoModeExtended.asi native-build\part-%%p\ >nul || exit /b 1
  start /b "" cmd /c "(native-build\native-test.exe "%GAME%" native-build\part-%%p\PhotoModeExtended.asi %%p >native-build\part-%%p\out.txt 2>&1 && echo passed>native-build\part-%%p\passed.txt) & echo done>native-build\part-%%p\done.txt"
)
set "MAIN=0"
native-build\native-test.exe "%GAME%" native-package\plugins\PhotoModeExtended.asi >native-build\main-out.txt 2>&1 || set "MAIN=1"
:waitparts
if not exist native-build\part-photo\done.txt (ping -n 2 127.0.0.1 >nul & goto waitparts)
if not exist native-build\part-menu\done.txt (ping -n 2 127.0.0.1 >nul & goto waitparts)
type native-build\main-out.txt
type native-build\part-photo\out.txt
type native-build\part-menu\out.txt
if not exist native-build\part-photo\passed.txt set "MAIN=1"
if not exist native-build\part-menu\passed.txt set "MAIN=1"
if not "%MAIN%"=="0" (
  echo.
  echo What failed:
  findstr /c:"Assertion failed" /c:"too busy" /c:"crash " native-build\main-out.txt native-build\part-photo\out.txt native-build\part-menu\out.txt
  exit /b 1
)
del /q native-package\plugins\PhotoModeExtended.dat 2>nul
copy /y "%VISE%\LICENSE" native-package\VISE-LICENSE >nul || exit /b 1
copy /y NATIVE.md native-package\README.md >nul || exit /b 1
echo Built and tested: native-package\plugins\PhotoModeExtended.asi
