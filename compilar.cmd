@echo off
setlocal
set "VSLANG=1033"
cd /d "%~dp0"
if not defined QTDIR (
 echo Defina QTDIR para o kit Qt MSVC x64 antes de compilar.
 exit /b 1
)
where /q cl.exe
if errorlevel 1 (
 echo Abra o x64 Native Tools Command Prompt do Visual Studio Build Tools.
 exit /b 1
)
set "PATH=%QTDIR%\bin;%PATH%"
python tools\build\setup_unicorn.py
if errorlevel 1 exit /b 1
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DCMAKE_PREFIX_PATH="%QTDIR%"
if errorlevel 1 exit /b 1
cmake --build build-release
if errorlevel 1 exit /b 1
windeployqt --release --no-translations --no-opengl-sw build-release\ark-launcher.exe
if errorlevel 1 exit /b 1
echo Launcher: build-release\ark-launcher.exe
