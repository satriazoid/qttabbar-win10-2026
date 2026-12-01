@echo off
rem ----------------------------------------------------
rem Build QTTabBarLite.dll (x64)
rem Uses MSVC if cl is on PATH, otherwise MinGW Makefiles.
rem ----------------------------------------------------
if not exist "build\" mkdir build
where cl >nul 2>nul
if %errorlevel%==0 (
    cmake -B build -A x64 -DCMAKE_BUILD_TYPE=Release
) else (
    cmake -G "MinGW Makefiles" -B build -DCMAKE_BUILD_TYPE=Release
)
if errorlevel 1 (
    echo CONFIGURE FAILED
    exit /b 1
)
cmake --build build
if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
)
echo DLL built: build\QTTabBarLite.dll