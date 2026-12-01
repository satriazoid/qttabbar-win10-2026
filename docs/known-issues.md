# Known Issues — v1

## KI-1 Tab navigasi shell (selesai)
Klik tab / Ctrl+TAB pindah folder via `IShellBrowser::BrowseObject`.
`+` buka folder picker; tab baru navigasi ke folder terpilih.
Belum ada: sync lintas-window, drag-reorder, history per-tab.

## KI-2 Ctrl+TAB butuh fokus strip
`WM_KEYDOWN` VK_TAB+VK_CONTROL hanya diterima saat strip punya fokus keyboard.
Belum ada hook keyboard global ke pane Explorer.

## KI-3 Satu host frame
`g_frame` global tunggal. Multi-window Explorer → hanya window terakhir di-hook.
Window lama kehilangan strip (subclass dilepas). Perlu vektor per-HWND untuk
multi-instance.

## KI-4 Overlay, bukan reflow
Strip digambar di y=0 menimpa konten Explorer. Konten tidak digeser turun.
Bisa menutupi toolbar/address bar tergantung layout.

## KI-5 DPI
Belum DPI-aware. Pada skala >100% ukuran tab bisa tidak pas.

## KI-6 Instalasi butuh admin
`DllRegisterServer` menulis HKLM (Approved + ShellServiceObjects). Butuh elevasi.

## KI-7 Load butuh restart Explorer
`ShellServiceObjects` dibaca saat Explorer start. Setelah `regsvr32`, restart
Explorer (`taskkill /f /im explorer.exe & start explorer`).

## KI-8 Belum di-build/di-test fisik
Toolchain C++ tidak ada di mesin dev saat ini. Kode belum dibuktikan compile.
Lihat `docs/build.md`.
