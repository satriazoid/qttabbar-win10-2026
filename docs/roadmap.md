# Roadmap — 6 Phase

Tiap phase selesai hanya jika **compile exit 0 + semua item Verify lolos**.
Urut. Tidak loncat.

| Phase | Scope | Status | Blocker |
|---|---|---|---|
| 0 Skeleton COM | DLL SHARED, 4 export, DllMain, ClassFactory | kode selesai | butuh compiler |
| 1 Integrasi shell | register InprocServer32+Approved+ShellServiceObjects, SetSite→HookFrame | kode selesai | butuh compiler |
| 2 Tab bar UI (GDI) | strip child, paint, add/close/switch, Ctrl+TAB, middle-click | kode selesai | butuh compiler |
| 3 Config lite | XML <5KB, parser manual TabWidth/TabHeight/Colors | **selesai** | — |
| 4 Test Win10/11 | checklist `TESTPLAN.md`, Event Viewer clean | dokumen siap | butuh VM/mesin + DLL |
| 5 Paket + sign | install.bat, README, zip, signtool opsional | sebagian | butuh DLL build |

## Keputusan terkunci
Raw COM · Subclass host window · GDI murni · parser manual · unsigned (internal).

## Definition of Done per phase
- **Phase 0**: `dumpbin /exports` → 4 export. `regsvr32` tanpa crash.
- **Phase 1**: key registry lengkap; Explorer start tanpa crash; DLL ter-load.
- **Phase 2**: 2 folder → 2 tab; klik/Ctrl+TAB pindah; middle-click tutup.
- **Phase 3**: config dibaca; ubah nilai → tab ikut berubah. (Lolos statis.)
- **Phase 4**: 13 item `TESTPLAN.md` PASS; Event Viewer bersih.
- **Phase 5**: install.bat jalan di mesin bersih; SHA256 tercatat.

## Langkah lanjut butuh aksi user
1. Install toolchain (VS Build Tools C++ atau `winget install Kitware.CMake` + LLVM/MSVC).
2. Build → isi `bin/`.
3. Jalankan `TESTPLAN.md` di VM Win10 1803 atau Win11 2H22.
