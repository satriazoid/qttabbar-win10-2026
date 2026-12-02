# Known Issues — v1

## KI-1 Tab navigasi shell (selesai)
Klik tab / Ctrl+TAB pindah folder via `IShellBrowser::BrowseObject`.
`+` buka folder picker; tab baru navigasi ke folder terpilih.
Strip punya baris sendiri di bawah search/address row; inner pane
(`ShellTabWindowClass`) di-resize pendek, DirectUI relayout anak sendiri.
Folder view tidak tertutup, skema layout Explorer utuh.
Belum ada: sync lintas-window, drag-reorder, history per-tab.

## KI-2 Ctrl+TAB butuh fokus strip (selesai)
Hook keyboard thread-local (`SetWindowsHookEx` WH_KEYBOARD) di thread UI
Explorer. Ctrl+TAB / Ctrl+Shift+TAB pindah tab tanpa perlu fokus strip.

## KI-3 Satu host frame
`g_frame` global tunggal. Multi-window Explorer → hanya window terakhir di-hook.
Window lama kehilangan strip (subclass dilepas). Perlu vektor per-HWND untuk
multi-instance.

## KI-4 Overlay, bukan reflow (selesai)
Strip di baris sendiri di bawah address bar; inner pane digeser turun &
 dipendekkan. Baseline client rect ditangkap sekali → tak ada drift. Tak menutupi
toolbar/address/folder view.

## KI-5 DPI (selesai)
Tinggi tab di-scale via `MulDiv(tabH, dpi, 96)` (`GetDpiForWindow`/`Strip_Dpi`).
Pada skala >100% ukuran tab menyesuaikan.

## KI-6 Instalasi butuh admin
`DllRegisterServer` menulis HKLM (Approved + ShellServiceObjects). Butuh elevasi.
Per-user: pakai `register_peruser.ps1` (HKCU, tanpa admin).

## KI-7 Load butuh restart Explorer
`ShellServiceObjects` dibaca saat Explorer start. Setelah `regsvr32`, restart
Explorer (`taskkill /f /im explorer.exe & start explorer`).

## KI-8 Build (selesai)
Toolchain MinGW portable (x64, static link, `-Os`). DLL ~773 KB, 0 crash saat
load di Explorer. Lihat `docs/build.md`.
