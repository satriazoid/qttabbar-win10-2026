@echo off
rem ----------------------------------------------------
rem Build QTTabBarLite.dll (x64)
rem ----------------------------------------------------
if not exist "build\" mkdir build
cmake -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
)
echo DLL built: build\QTTabBarLite.dll
