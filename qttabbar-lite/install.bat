@echo off
rem Requires admin. Run from elevated prompt.
regsvr32 /s "%~dp0QTTabBarLite.dll"
taskkill /f /im explorer.exe
start "" explorer.exe
