@echo off
rem ----------------------------------------------------
rem Verify 4 COM exports in the built DLL
rem ----------------------------------------------------
set DLL=%~dp0build\QTTabBarLite.dll
if not exist "%DLL%" (
    echo ERROR: %DLL% not found. Run build.cmd first.
    exit /b 1
)
dumpbin /exports "%DLL%"
echo.
echo Expected: DllGetClassObject, DllCanUnloadNow, DllRegisterServer, DllUnregisterServer