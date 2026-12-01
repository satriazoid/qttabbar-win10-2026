# Arsitektur — QTTabBarLite

## 1. Peta file
| File | Isi |
|---|---|
| `src/QTTabBarLite.cpp` | Seluruh implementasi (COM + UI + config + registry). ~400 baris. |
| `include/QTTabBarLite.h` | Header kosong/minimal (dokumentasi CLSID & export). |
| `qttabbar-lite.def` | Daftar 4 export. |
| `CMakeLists.txt` | `add_library(SHARED)`, link win32 libs. |
| `configs/QTTabBarLiteConfig.xml` | Config runtime, 250 byte. |
| `TESTPLAN.md` | Checklist uji Phase 4. |
| `docs/` | PRD, arsitektur, roadmap, build, known issues, release. |

## 2. Identitas COM
- CLSID: `{71544241-0001-0000-0000-000000000001}`
- ThreadingModel: `Apartment`
- Interface: `IShellService` (wajib untuk `ShellServiceObjects`), `IObjectWithSite`
- Refcount: `volatile LONG m_ref` per objek + `g_lockCount` global
  (diinkremen oleh ctor objek & factory, dekremen oleh dtor).

## 3. Alur load
```
regsvr32 QTTabBarLite.dll
  └─ DllRegisterServer()
       ├─ HKCR\CLSID\{..}\InprocServer32        = path dll
       ├─ HKCR\CLSID\{..}\InprocServer32 ThreadingModel = Apartment
       ├─ HKCR\CLSID\{..}\AppID                 = CLSID
       ├─ HKLM\...\Shell Extensions\Approved\{..} = "QTTabBarLite"
       └─ HKLM\...\Explorer\ShellServiceObjects\{..} = "QTTabBarLite"

Explorer start
  └─ CoCreateInstance(CLSID)          // via ShellServiceObjects
       ├─ DllGetClassObject → QTTabBarFactory
       ├─ CreateInstance → QTTabBarLite
       └─ QI(IID_IShellService) → IShellService::SetServices(provider)
            ├─ provider->QueryService(SID_STopLevelBrowser, IID_IShellBrowser)
            ├─ IShellBrowser::GetWindow(&frame)
            └─ HookFrame(frame)
                 ├─ Strip_RegisterClass()
                 ├─ Strip_Create(frame)     // child window GDI
                 ├─ SetPropW(frame, FRAME_PROP, &g_frame)
                 └─ SetWindowSubclass(frame, FrameProc, 1, 0)
```

### 3.1 Detail `IShellService::SetServices`

`SetServices(IServiceProvider* pSP)` dipanggil Explorer sesudah objek dibuat. Alur:

1. Validasi `pSP` tidak null (tanpa ini → `E_POINTER`).
2. `pSP->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, (void**)&sb)` → dapat `IShellBrowser`.
3. `sb->GetWindow(&frame)` → dapat HWND window frame Explorer.
4. Panggil `HookFrame(frame)` (gabung ke `Section 3`).
5. Rilis `sb`.

Alternatif (bila `SetServices` tidak dijalankan, misal mekanisme lain memanggil `SetSite`): `IObjectWithSite::SetSite(site)` juga melakukan query `IID_IShellBrowser` dari `site` lalu `HookFrame(frame)`.

Kedua jalur aman; jika `QueryService` gagal, tidak terjadi crash (return `E_FAIL`, hook tidak aktif).

Rel:- `SID_STopLevelBrowser` = `{4C96BE40-915C-11CF-8D91-00AA00C0F6F6}`.
- `IShellBrowser` = `{000214E2-0000-0000-C000-000000000046}`.

## 4. UI / message flow
- `StripProc` (child strip): `WM_PAINT` gambar tab, `WM_LBUTTONDOWN`
  pilih tab / tambah tab, `WM_MBUTTONDOWN` tutup tab, `WM_KEYDOWN`
  Ctrl+TAB ganti tab, `WM_GETDLGCODE` ambil semua key.
- State per-window: `StripCtx` disimpan di `GWLP_USERDATA` milik strip.
- `FrameProc` (host Explorer): `WM_SIZE` → strip di-`MoveWindow` ke
  `(0,0,lebar,tabH)`; `WM_NCDESTROY` → destroy strip, hapus prop,
  reset `g_frame`. Forward via `DefSubclassProc`.
- State host: `FrameCtx* ` di property window `FRAME_PROP`
  (BUKAN `GWLP_USERDATA` — jangan timpa data internal Explorer).

## 5. Config
Schema (250 byte):
```xml
<QTTabBarLite>
  <TabWidth>120</TabWidth>       <!-- 40..400 -->
  <TabHeight>29</TabHeight>      <!-- 16..80 -->
  <ColorActive>15987699</ColorActive>     <!-- COLORREF -->
  <ColorInactive>14803425</ColorInactive>
</QTTabBarLite>
```
Parser: `Cfg_GrabInt()` cari `<tag>`…`<`, `atoi`, tanda `found`.
Lokasi file: direktori DLL (`GetModuleFileNameW` → `PathRemoveFileSpecW`).
Dibaca sekali (`g_cfg.loaded`).

## 6. Global state (single-instance)
| Global | Fungsi |
|---|---|
| `g_hInst` | HINSTANCE DLL |
| `g_lockCount` | penentu `DllCanUnloadNow` |
| `g_cfg` | config hasil parse |
| `g_strip` | StripCtx aktif (pointer, juga di GWLP_USERDATA) |
| `g_frame` | FrameCtx satu-satunya host |

Implikasi: hanya SATU host frame didukung. Multi-window Explorer →
window terakhir menang (lihat known-issues KI-3).

## 7. Batasan desain v1
- Strip digambar sebagai overlay di y=0; konten Explorer tidak digeser.
- Tab tidak terhubung ke navigasi shell (tidak ada model tab nyata).
- Ctrl+TAB hanya saat strip punya fokus keyboard.

## 8. Catatan pembangun (blockers)
- Build C++ belum bisa dijalankan di mesin ini (tidak ada compiler MSVC/cl/cmakes). Perintah `cmake --build .` menunggu toolchain.
- `regsvr32` harus dijalankan **sebagai Administrator** (menulis HKLM). Tanpa elevate, Registry Approved/ShellServiceObjects tidak dibuat dan Explorer tidak memuat ekstensi.
- File konfigurasi `QTTabBarLiteConfig.xml` harus diletakkan di direktori yang sama dengan `QTTabBarLite.dll` saat runtime; saat build belum ada, gunakan file dari `configs/QTTabBarLiteConfig.xml` (250 byte) dan copy tersebut bersama DLL.
- Pada sistem 64‑bit, pastikan build target `x64` (CMake `-A x64`), karena Explorer 64‑bit abaikan In‑proc server 32‑bit meski sudah terdaftar.
