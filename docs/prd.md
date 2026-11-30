# PRD — QTTabBarLite

## 1. Ringkasan
QTTabBarLite = tab bar ringan untuk File Explorer Windows. Satu DLL COM
(`QTTabBarLite.dll`), tanpa .NET / Qt / ATL / MFC. Registrasi via `regsvr32`.
Tab strip digambar sendiri (GDI) di atas host window Explorer.

## 2. Target platform
- Windows 10 19044+ (dev machine: 10.0.19044 LTSC)
- Windows 11 2H22 (uji lanjutan)

## 3. Keputusan arsitektur (TERKUNCI)
| Area | Pilihan |
|---|---|
| COM | Raw COM, tanpa ATL/MFC |
| Integrasi shell | Subclass host window Explorer + strip sendiri |
| Rendering | GDI murni (`FillRect`/`TextOutW`), tanpa GDI+ |
| Config | Parser manual `<tag>nilai</tag>`, tanpa pugixml |
| Packaging | Unsigned (internal testing) |

Keputusan ini tidak boleh diubah tanpa revisi dokumen ini.

## 4. Functional requirements
- **FR-1** `regsvr32 QTTabBarLite.dll` sukses tanpa crash; `regsvr32 /u` bersih.
- **FR-2** Export 4 fungsi: `DllGetClassObject`, `DllCanUnloadNow`,
  `DllRegisterServer`, `DllUnregisterServer`.
- **FR-3** DLL ter-load ke proses Explorer setelah login berikutnya
  (`ShellServiceObjects`).
- **FR-4** Tab strip muncul di atas pane Explorer.
- **FR-5** Tab bisa ditambah (klik `+`), ditutup (middle-click), dipindah
  (klik kiri / Ctrl+TAB saat strip fokus).
- **FR-6** Config `QTTabBarLiteConfig.xml` dibaca saat load: `TabWidth`,
  `TabHeight`, `ColorActive`, `ColorInactive`.
- **FR-7** Default aman bila config hilang/korup (lebar 120, tinggi 29).
- **FR-8** Tidak meninggalkan key registry setelah unregister.

## 5. Non-goals
- Plugin system, preview pane, command bar, groups, recent tabs.
- Skinning/theming lanjutan, multi-bahasa.
- Multi-monitor DPI-aware penuh (v1: None-DPI, menyusul).
- Sinkronisasi tab dengan navigasi Explorer (v1 tab bersifat kosmetik).

## 6. Non-functional
- Ukuran DLL target < 100 KB (realistis 50–90 KB).
- Tanpa alokasi per-frame di WM_PAINT selain brush/pen sementara.
- Tidak boleh crash Explorer; semua akses pointer global dicek null.
- Registrasi butuh admin (menulis HKLM Approved + ShellServiceObjects).

## 7. Kriteria sukses per phase
Lihat `docs/roadmap.md`. Suatu phase dianggap selesai hanya jika
**compile exit 0 + semua item Verify-nya lolos**.

## 8. Pembatasan v1 (diketahui, didokumentasikan)
Lihat `docs/known-issues.md`.
