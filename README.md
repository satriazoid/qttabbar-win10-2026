# QTTabBar – Lightweight Win32 Tabbed Explorer

A pure‑C++ extension for Windows 10/11 that adds tabbed windows inside File Explorer.
No .NET Framework required, no Qt libraries. Built as a single COM server (`DllRegisterServer`)
and registered via `IShellBrowser`.

## Features (core only)
- Create / delete / close tabs.
- Switch between tabs (Ctrl+TAB).
- Scroll within a tab.

## Requirements
- Windows 10/11
- Visual Studio 2019+ (MSBuild) or MinGW/Clang

## Build
```
msbuild QTTabBarLite.sln /p:GenerateAssemblyForDebug=true /out:QTTabBarLite.dll
```
Target both `x86-64` and `win32`. Output one DLL (~300–600 KB vs multi‑MB with Qt).
