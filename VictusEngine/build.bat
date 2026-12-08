@echo off
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
    echo CMake was not found. Install it from https://cmake.org/download/ and run build.bat again.
    pause
    exit /b 1
)

echo Configuring...
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :fail

echo Building...
cmake --build build --config Release
if errorlevel 1 goto :fail

copy /Y "build\Release\VictusEngine.exe" "VictusEngine.exe" >nul
echo.
echo Done. VictusEngine.exe is in this folder.
pause
exit /b 0

:fail
echo.
echo Build failed. Check the errors above.
pause
exit /b 1
