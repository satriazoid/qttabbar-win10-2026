# QTTabBarLite — Lightweight Win32 Tabbed Explorer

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
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build          # builds QTTabBarLite.dll (x86-64 + win32)
```
Target both `x86-64` and `win32`. Output one DLL (~300–600 KB vs multi‑MB with Qt).

## Install
Run `qttabbar-lite\install.bat` after building:
- copies `qttabbar-lite.dll` and `QTTabBarLiteConfig.xml`
- runs `regsvr32 /s /u qttabbar-lite.dll`
- launches `explorer.exe`

## Test (Phase 4 checklist)
| # | Aksi | Harapan |
|---|---|---|
| 1 | `dumpbin /exports QTTabBarLite.dll` | 4 export: DllGetClassObject, DllCanUnloadNow, DllRegisterServer, DllUnregisterServer |
| 2 | `regsvr32 /s /u QTTabBarLite.dll` | tidak crash, exit 0 |
| 3 | `reg query HKCR\CLSID\{71544241-0001-0000-0000-000000000001\}\InprocServer32` | key ada, default = path DLL |
| 4 | Restart explorer → tab strip muncul di atas pane | |
| 5 | Tab switch Ctrl+TAB, middle-click tutup, scroll tab | |
| 6 | Event Viewer tanpa error | |

## Known issues (v1)
- Tab switching hanya saat strip fokus keyboard (hook WM_KEYDOWN VK_TAB+VK_CONTROL).
- Tidak terhubung ke navigasi shell (tab kosmetik).
- Ctrl+TAB belum fully wired di fase 2 (sisi strip masih global).

See `docs/prd.md` & `docs/architecture.md` for full design.
