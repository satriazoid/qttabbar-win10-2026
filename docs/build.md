# Build — QTTabBarLite

## Prasyarat
Salah satu toolchain:
- Visual Studio Build Tools (C++ workload) → `cl`, `cmake`, `msbuild`
- CMake + LLVM/MSVC: `winget install Kitware.CMake` lalu `winget install LLVM.LLVM`
- MinGW-w64 (g++)

Cek: `where cl cmake g++`.

## CMake
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Output: `build/QTTabBarLite.dll` (atau `bin/` bila di-copy).

## Verifikasi
```cmd
dumpbin /exports build\QTTabBarLite.dll
```
Harus tampil 4 export:
`DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`, `DllUnregisterServer`.

## Registrasi (butuh admin)
```cmd
regsvr32 /s build\QTTabBarLite.dll
regsvr32 /s /u build\QTTabBarLite.dll
```

## Catatan
- Target Win32 + x64 (Win10 19044, Win11 2H22).
- `/W4 /EHsc` aktif untuk MSVC via `CMakeLists.txt`.
- Link libs: ole32 shell32 user32 gdi32 advapi32 shlwapi comctl32.
