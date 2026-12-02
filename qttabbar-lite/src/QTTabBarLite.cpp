#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <strsafe.h>
#include <cstdlib>
#include <cerrno>

// {71544241-0001-0000-0000-000000000001}
static const CLSID CLSID_QTTabBarLite =
    {0x71544241,0x0001,0x0000,{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01}};

// Context-menu handler CLSID {71544241-0002-0000-0000-000000000002}
static const CLSID CLSID_QTTabMenu =
    {0x71544241,0x0002,0x0000,{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02}};

// Shell service interface used by ShellServiceObjects.
// MinGW's shdeprecated.h declares a different IShellService (SetOwner),
// so declare the real one locally with the documented IID.
// {5836FB00-8187-11CF-A12B-00AA004AE837}
static const IID IID_IShellServiceLocal =
    {0x5836FB00,0x8187,0x11CF,{0xA1,0x2B,0x00,0xAA,0x00,0x4A,0xE8,0x37}};
struct IShellService : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetServices(IServiceProvider* pProvider) = 0;
};

static HINSTANCE g_hInst = nullptr;
static LONG g_lockCount = 0;

// ---------- config ----------
struct Cfg {
    int tabW = 120;
    int tabH = 29;
    bool loaded = false;
};
static Cfg g_cfg;

// Strip background follows Explorer's chrome color (sampled at runtime).
static COLORREF g_chromeBg = RGB(0xFA,0xFA,0xFA);

static COLORREF Shift(COLORREF c, int d) {
    int r = GetRValue(c) + d, g = GetGValue(c) + d, b = GetBValue(c) + d;
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return RGB(r, g, b);
}

static bool DarkBg(COLORREF c) {
    return (GetRValue(c) * 30 + GetGValue(c) * 59 + GetBValue(c) * 11) < 128 * 256;
}

static bool GrabInt(const char* s, const char* tag, int* out) {
    const char* open = strstr(s, tag);
    if (!open) return false;
    const char* a = open + strlen(tag);
    char* end = nullptr;
    long n = strtol(a, &end, 10);
    if (end == a) return false;
    if (n < -1000000 || n > 1000000) return false;
    *out = (int)n; return true;
}

static void Cfg_Load() {
    if (g_cfg.loaded) return;
    g_cfg.loaded = true;

    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(g_hInst, path, MAX_PATH)) return;
    if (!PathRemoveFileSpecW(path)) return;
    if (!PathAppendW(path, L"QTTabBarLiteConfig.xml")) return;

    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;

    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz > 32768) { CloseHandle(h); return; }

    char buf[32769];
    DWORD rd = 0;
    BOOL ok = ReadFile(h, buf, sz, &rd, nullptr);
    CloseHandle(h);
    if (!ok || rd == 0) return;
    buf[rd] = 0;

    int v;
    if (GrabInt(buf, "<TabWidth>", &v) && v >= 40 && v <= 400) g_cfg.tabW = v;
    if (GrabInt(buf, "<TabHeight>", &v) && v >= 16 && v <= 80) g_cfg.tabH = v;
    // Color tags are intentionally ignored: colors are theme-derived so they
    // stay correct in dark/light mode. Stale light values would break dark mode.
}

// ---------- strip ----------
static const wchar_t* STRIP_CLASS = L"QTTabBarLiteTabStrip";
struct TabInfo {
    wchar_t title[64];
    wchar_t path[260];   // target folder; empty = no navigation
};
enum { MAX_TABS = 32 };

struct FrameCtx; // defined below; strip activates tabs through it
static const wchar_t* FRAME_PROP = L"QTTabBarLiteFrameCtx";
static void NavigateTab(FrameCtx* fc, const wchar_t* path);
struct StripCtx {
    TabInfo tabs[MAX_TABS];
    int count = 0;
    int active = 0;
    int hover = -1;      // tab under mouse, -1 = none
    int hoverClose = -1; // tab whose close button is hovered
};

static StripCtx* Strip_Get(HWND h) { return (StripCtx*)GetWindowLongPtrW(h, GWLP_USERDATA); }

static UINT Strip_Dpi(HWND hwnd) {
    UINT dpi = 96;
    HMODULE hmod = GetModuleHandleW(L"user32.dll");
    if (hmod) {
        auto GetDpiForWindow = (UINT (WINAPI*)(HWND))GetProcAddress(hmod, "GetDpiForWindow");
        if (GetDpiForWindow) dpi = GetDpiForWindow(hwnd);
    }
    return dpi ? dpi : 96;
}

static void Strip_Render(HDC hdc, HWND hwnd, StripCtx* c, const RECT& rc) {
    bool dark = DarkBg(g_chromeBg);
    COLORREF fg = dark ? RGB(0xE0,0xE0,0xE0) : RGB(0x20,0x20,0x20);
    COLORREF line = dark ? RGB(0x40,0x40,0x40) : RGB(0xC8,0xC8,0xC8);
    HBRUSH bg = CreateSolidBrush(g_chromeBg);
    FillRect(hdc, &rc, bg); DeleteObject(bg);
    int tabH = MulDiv(g_cfg.tabH, (int)Strip_Dpi(hwnd), 96);
    int x = 4;
    for (int i = 0; i < c->count; ++i) {
        bool active = (i == c->active);
        bool hover = (i == c->hover);
        RECT r = {x, 0, x + g_cfg.tabW, tabH};
        // Colors are always theme-derived so the strip never clashes with a
        // dark Explorer. Active = accent blue; inactive = chrome slightly
        // lightened (dark) or darkened (light). Config color overrides are not
        // applied here because stale light values would break dark mode.
        COLORREF fill;
        if (active)
            fill = dark ? RGB(0x3A,0x96,0xDD) : RGB(0x00,0x78,0xD7);
        else
            fill = Shift(g_chromeBg, dark ? 22 : -14);
        if (hover && !active) fill = Shift(fill, dark ? 12 : -8);
        HBRUSH b = CreateSolidBrush(fill);
        FillRect(hdc, &r, b); DeleteObject(b);
        // top accent line on active tab
        HPEN p = CreatePen(PS_SOLID, 2, active ? (dark ? RGB(0x4A,0xA8,0xE8) : RGB(0x00,0x78,0xD7)) : line);
        HPEN op = (HPEN)SelectObject(hdc, p);
        MoveToEx(hdc, r.left, r.top + 1, nullptr);
        LineTo(hdc, r.right, r.top + 1);
        SelectObject(hdc, op); DeleteObject(p);
        // bottom separator
        HPEN p2 = CreatePen(PS_SOLID, 1, line);
        op = (HPEN)SelectObject(hdc, p2);
        MoveToEx(hdc, r.left, r.bottom - 1, nullptr);
        LineTo(hdc, r.right, r.bottom - 1);
        SelectObject(hdc, op); DeleteObject(p2);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, active ? RGB(0xFF,0xFF,0xFF) : fg);
        TextOutW(hdc, r.left + 8, r.top + (tabH - 16) / 2,
                 c->tabs[i].title, (int)wcslen(c->tabs[i].title));
        // close button
        int cx = r.right - 16;
        int cy = r.top + (tabH - 12) / 2;
        HPEN pc = CreatePen(PS_SOLID, 1, (i == c->hoverClose) ? RGB(0xB0,0x00,0x00) : fg);
        op = (HPEN)SelectObject(hdc, pc);
        MoveToEx(hdc, cx + 3, cy + 3, nullptr);
        LineTo(hdc, cx + 9, cy + 9);
        MoveToEx(hdc, cx + 9, cy + 3, nullptr);
        LineTo(hdc, cx + 3, cy + 9);
        SelectObject(hdc, op); DeleteObject(pc);
        x += g_cfg.tabW;
    }
    SetBkMode(hdc, TRANSPARENT); SetTextColor(hdc, fg);
    TextOutW(hdc, x + 6, 6, L"+", 1);
}

static void Strip_Paint(HWND hwnd, StripCtx* c) {
    PAINTSTRUCT ps; HDC hdcScreen = BeginPaint(hwnd, &ps);
    RECT rc; GetClientRect(hwnd, &rc);
    if (rc.right <= rc.left || rc.bottom <= rc.top) { EndPaint(hwnd, &ps); return; }

    // Double-buffer: compose the whole strip in memory, then blit once. Avoids
    // the white flash on resize (unpainted background showing through mid-repaint).
    HDC hdc = CreateCompatibleDC(hdcScreen);
    HBITMAP bmp = CreateCompatibleBitmap(hdcScreen, rc.right, rc.bottom);
    HBITMAP obmp = (HBITMAP)SelectObject(hdc, bmp);

    Strip_Render(hdc, hwnd, c, rc);

    BitBlt(hdcScreen, 0, 0, rc.right, rc.bottom, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, obmp);
    DeleteObject(bmp);
    DeleteDC(hdc);
    EndPaint(hwnd, &ps);
}

static void ActivateTab(HWND strip, StripCtx* c, int idx) {
    if (!c || idx < 0 || idx >= c->count) return;
    c->active = idx;
    HWND frame = GetParent(strip);
    FrameCtx* fc = frame ? (FrameCtx*)GetPropW(frame, FRAME_PROP) : nullptr;
    if (fc) NavigateTab(fc, c->tabs[idx].path);
    InvalidateRect(strip, nullptr, TRUE);
}

static bool PickFolder(HWND owner, wchar_t* out, int cch) {
    BROWSEINFOW bi = {0};
    bi.hwndOwner = owner;
    bi.lpszTitle = L"Pilih folder untuk tab baru";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return false;
    bool ok = SHGetPathFromIDListW(pidl, out) != FALSE;
    CoTaskMemFree(pidl);
    if (ok) out[cch - 1] = 0;
    return ok;
}

static LRESULT CALLBACK StripProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StripCtx* c = Strip_Get(hwnd);
    switch (msg) {
    case WM_ERASEBKGND: return 1;  // background fully painted in WM_PAINT (no flash)
    case WM_PAINT: if (c) Strip_Paint(hwnd, c); return 0;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_KEYDOWN:
        if (!c) break;
        if ((GetKeyState(VK_CONTROL) & 0x8000) && wp == VK_TAB && c->count > 1) {
            ActivateTab(hwnd, c, (c->active + 1) % c->count);
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (!c) break; {
            int x = GET_X_LPARAM(lp);
            if (x < 4 + c->count * g_cfg.tabW) {
                int idx = (x - 4) / g_cfg.tabW;
                if (idx >= 0 && idx < c->count) {
                    // close button hit?
                    if (x >= (4 + idx * g_cfg.tabW) + g_cfg.tabW - 16 &&
                        x < (4 + idx * g_cfg.tabW) + g_cfg.tabW - 6) {
                        for (int i = idx; i < c->count - 1; ++i)
                            c->tabs[i] = c->tabs[i + 1];
                        c->count--;
                        if (c->count == 0) c->active = 0;
                        else if (c->active >= c->count) c->active = c->count - 1;
                    } else {
                        ActivateTab(hwnd, c, idx);
                    }
                    InvalidateRect(hwnd, nullptr, TRUE);
                }
            } else {
                if (c->count < MAX_TABS) {
                    wchar_t folder[260];
                    if (PickFolder(hwnd, folder, 260)) {
                        lstrcpynW(c->tabs[c->count].path, folder, 260);
                        const wchar_t* name = PathFindFileNameW(folder);
                        lstrcpynW(c->tabs[c->count].title, (name && *name) ? name : folder, 64);
                        c->count++;
                        ActivateTab(hwnd, c, c->count - 1);
                    }
                }
                InvalidateRect(hwnd, nullptr, TRUE);
            }
        }
        return 0;
    case WM_MOUSEMOVE:
        if (!c) break; {
            int x = GET_X_LPARAM(lp);
            int idx = (x - 4) / g_cfg.tabW;
            if (x < 4 || idx >= c->count) idx = -1;
            int newClose = (idx >= 0 && x >= (4 + idx * g_cfg.tabW) + g_cfg.tabW - 16) ? idx : -1;
            if (idx != c->hover || newClose != c->hoverClose) {
                c->hover = idx;
                c->hoverClose = newClose;
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
        }
        return 0;
    case WM_MOUSELEAVE:
        if (!c) break;
        if (c->hover != -1 || c->hoverClose != -1) {
            c->hover = -1; c->hoverClose = -1;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    case WM_MBUTTONDOWN:
        if (!c) break; {
            int idx = (GET_X_LPARAM(lp) - 4) / g_cfg.tabW;
            if (idx >= 0 && idx < c->count) {
                for (int i = idx; i < c->count - 1; ++i)
                    c->tabs[i] = c->tabs[i + 1];
                c->count--;
                if (c->count == 0) c->active = 0;
                else if (c->active >= c->count) c->active = c->count - 1;
                InvalidateRect(hwnd, nullptr, TRUE);
            }
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void Strip_RegisterClass() {
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.lpfnWndProc = StripProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = STRIP_CLASS;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;  // painted entirely in WM_PAINT (no flash)
    RegisterClassExW(&wc);
}

static HWND Strip_Create(HWND parent) {
    StripCtx* c = new StripCtx();
    lstrcpynW(c->tabs[0].title, L"C:\\", 64);
    lstrcpynW(c->tabs[0].path, L"C:\\", 260);  // default folder
    c->count = 1;
    int tabH = MulDiv(g_cfg.tabH, (int)Strip_Dpi(parent), 96);
    HWND h = CreateWindowExW(0, STRIP_CLASS, L"", WS_CHILD | WS_VISIBLE,
                             0, 0, 400, tabH, parent, nullptr, g_hInst, nullptr);
    if (h) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)c);
    return h;
}

// ---------- frame subclass ----------
struct FrameCtx {
    HWND frame = nullptr;   // top-level cabinet frame (strip parent)
    HWND inner = nullptr;   // ShellTabWindowClass (file pane); resized to make room
    HWND strip = nullptr;
    IShellBrowser* browser = nullptr;
    int subId = 1;
    FrameCtx* next = nullptr;
};

static HWND g_frame = nullptr;
static FrameCtx* g_frameList = nullptr;

static void NavigateTab(FrameCtx* fc, const wchar_t* path) {
    if (!fc || !fc->browser || !path || path[0] == L'\0') return;
    PIDLIST_ABSOLUTE pidl = nullptr;
    if (SUCCEEDED(SHParseDisplayName(path, nullptr, &pidl, 0, nullptr)) && pidl) {
        fc->browser->BrowseObject(pidl, SBSP_ABSOLUTE);
        CoTaskMemFree(pidl);
    }
}

static HHOOK g_keyboardHook = nullptr;
static void UninstallKeyboardHook();
static HWND FindInnerPane(HWND root);
static HWND FindReBar(HWND root);

static LRESULT CALLBACK FrameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                  UINT_PTR /*idSubclass*/, DWORD_PTR /*refData*/) {
    FrameCtx* fc = (FrameCtx*)GetPropW(hwnd, FRAME_PROP);
    if (!fc) return DefSubclassProc(hwnd, msg, wp, lp);
    if (msg == WM_TIMER && wp == 1) {
        KillTimer(hwnd, 1);
        PostMessageW(hwnd, WM_SIZE, 0, 0);
        return 0;
    }
    if (msg == WM_SIZE && fc->strip) {
        LRESULT r = DefSubclassProc(hwnd, msg, wp, lp);  // let Explorer lay out first
        RECT rc; GetClientRect(hwnd, &rc);
        int tabH = MulDiv(g_cfg.tabH, (int)Strip_Dpi(hwnd), 96);
        if (!fc->inner || !IsWindow(fc->inner)) fc->inner = FindInnerPane(hwnd);
        if (fc->inner && IsWindow(fc->inner)) {
            // Anchor to the ReBar (address band): Explorer keeps it correctly
            // positioned every layout, so deriving from it is idempotent and
            // never drifts (unlike caching the pane rect, which goes stale when
            // the window is moved/resized while off-screen).
            HWND rebar = FindReBar(hwnd);
            RECT anchor;
            bool have = false;
            if (rebar && IsWindow(rebar)) {
                GetWindowRect(rebar, &anchor);
                POINT tl = {anchor.left, anchor.bottom};
                ScreenToClient(hwnd, &tl);
                anchor.left = tl.x; anchor.top = tl.y;
                have = true;
            } else {
                // fallback: top of inner pane
                RECT ir; GetWindowRect(fc->inner, &ir);
                POINT tl = {ir.left, ir.top};
                ScreenToClient(hwnd, &tl);
                anchor.left = tl.x; anchor.top = tl.y;
                anchor.right = ir.right - ir.left; anchor.bottom = 0;
                have = true;
            }
            if (have) {
                int x = anchor.left;
                int y = anchor.top;              // just below the address band
                int w = rc.right - x;            // full to right edge
                RECT ir; GetWindowRect(fc->inner, &ir);
                POINT bl = {ir.left, ir.bottom}; ScreenToClient(hwnd, &bl);
                int bottom = bl.y;               // stays above the status bar
                int ph = bottom - (y + tabH);
                if (ph < 0) ph = 0;
                // Atomic move of both children in one pass: no intermediate
                // frame where a gap shows a white sliver during resize.
                HDWP dwp = BeginDeferWindowPos(2);
                if (dwp) {
                    dwp = DeferWindowPos(dwp, fc->strip, HWND_TOP, x, y, w, tabH,
                                         SWP_NOACTIVATE);
                    dwp = DeferWindowPos(dwp, fc->inner, nullptr, x, y + tabH, w, ph,
                                         SWP_NOACTIVATE | SWP_NOZORDER);
                    if (dwp) EndDeferWindowPos(dwp);
                }
                BringWindowToTop(fc->strip);
            }
        } else {
            MoveWindow(fc->strip, 0, 0, rc.right, tabH, TRUE);
        }
        return r;
    } else if (msg == WM_NCDESTROY) {
        if (fc->strip) DestroyWindow(fc->strip);
        if (fc->browser) { fc->browser->Release(); fc->browser = nullptr; }
        RemovePropW(hwnd, FRAME_PROP);
        RemoveWindowSubclass(hwnd, FrameProc, fc->subId);
        // unlink from list
        FrameCtx** it = &g_frameList;
        while (*it) {
            if (*it == fc) { *it = fc->next; break; }
            it = &(*it)->next;
        }
        if (g_frame == hwnd) g_frame = nullptr;
        delete fc;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static void UnhookFrame() {
    while (g_frameList) {
        FrameCtx* fc = g_frameList;
        if (fc->frame && IsWindow(fc->frame)) {
            RemoveWindowSubclass(fc->frame, FrameProc, fc->subId);
            RemovePropW(fc->frame, FRAME_PROP);
        }
        g_frameList = fc->next;
        if (fc->browser) fc->browser->Release();
        delete fc;
    }
    g_frame = nullptr;
    UninstallKeyboardHook();
}

// Thread-local keyboard hook (KI-2). Scoped to the Explorer UI thread that
// loaded us, so Ctrl+TAB in other apps is untouched.
static LRESULT CALLBACK KeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0 && wParam == VK_TAB && (GetKeyState(VK_CONTROL) & 0x8000)) {
        FrameCtx* fc = g_frame ? (FrameCtx*)GetPropW(g_frame, FRAME_PROP) : nullptr;
        if (fc && fc->strip) {
            StripCtx* c = Strip_Get(fc->strip);
            if (c && c->count > 1) {
                bool back = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                int n = c->count;
                int idx = back ? (c->active - 1 + n) % n : (c->active + 1) % n;
                ActivateTab(fc->strip, c, idx);
                return 1;
            }
        }
    }
    return CallNextHookEx(g_keyboardHook, nCode, wParam, lParam);
}

static void InstallKeyboardHook() {
    if (!g_keyboardHook)
        g_keyboardHook = SetWindowsHookExW(WH_KEYBOARD, KeyboardProc, g_hInst,
                                           GetCurrentThreadId());
}

static void UninstallKeyboardHook() {
    if (g_keyboardHook) {
        UnhookWindowsHookEx(g_keyboardHook);
        g_keyboardHook = nullptr;
    }
}

static HWND FindInnerPane(HWND root) {
    struct Ctx { HWND found; } c{nullptr};
    EnumChildWindows(root, [](HWND h, LPARAM lp)->BOOL {
        wchar_t cls[64];
        GetClassNameW(h, cls, 64);
        if (lstrcmpW(cls, L"ShellTabWindowClass") == 0) {
            reinterpret_cast<Ctx*>(lp)->found = h;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&c));
    return c.found;
}

static HWND FindReBar(HWND root) {
    struct Ctx { HWND found; } c{nullptr};
    EnumChildWindows(root, [](HWND h, LPARAM lp)->BOOL {
        wchar_t cls[64];
        GetClassNameW(h, cls, 64);
        if (lstrcmpW(cls, L"ReBarWindow32") == 0) {
            RECT r; GetWindowRect(h, &r);
            if (r.right - r.left > 200) { reinterpret_cast<Ctx*>(lp)->found = h; return FALSE; }
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&c));
    return c.found;
}

// Detect Explorer's theme from the registry (reliable even when the window is
// off-screen, where pixel sampling returns black). AppsUseLightTheme=0 => dark.
static void SampleChrome(HWND /*frame*/) {
    DWORD light = 1, sz = sizeof(light);
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0, KEY_READ, &k) == ERROR_SUCCESS) {
        RegQueryValueExW(k, L"AppsUseLightTheme", nullptr, nullptr, (BYTE*)&light, &sz);
        RegCloseKey(k);
    }
    g_chromeBg = light ? RGB(0xF3,0xF3,0xF3) : RGB(0x20,0x20,0x20);
}

static void HookFrame(HWND browserWin, IShellBrowser* browser) {
    if (!browserWin) return;
    HWND frame = GetAncestor(browserWin, GA_ROOT);
    if (!frame) frame = browserWin;
    FrameCtx* existing = (FrameCtx*)GetPropW(frame, FRAME_PROP);
    if (existing) { // already hooked; just attach browser if missing
        if (browser && !existing->browser) { existing->browser = browser; browser->AddRef(); }
        return;
    }
    Cfg_Load();
    Strip_RegisterClass();
    SampleChrome(frame);
    FrameCtx* fc = new FrameCtx();
    fc->frame = frame;
    fc->inner = FindInnerPane(frame);
    fc->strip = Strip_Create(frame);
    if (browser) { fc->browser = browser; browser->AddRef(); }
    fc->next = g_frameList;
    g_frameList = fc;
    SetPropW(frame, FRAME_PROP, fc);
    SetWindowSubclass(frame, FrameProc, fc->subId, 0);
    g_frame = frame;
    InstallKeyboardHook();
    PostMessageW(frame, WM_SIZE, 0, 0);  // force initial strip layout
    SetTimer(frame, 1, 400, nullptr);    // retry once pane is laid out
}

// ---------- COM object ----------
class QTTabBarLite : public IShellService, public IObjectWithSite {
public:
    QTTabBarLite() { InterlockedIncrement(&g_lockCount); }
    ~QTTabBarLite() { InterlockedDecrement(&g_lockCount); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IShellServiceLocal)
            *ppv = static_cast<IShellService*>(this);
        else if (riid == IID_IObjectWithSite)
            *ppv = static_cast<IObjectWithSite*>(this);
        if (*ppv) { AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&m_ref); }
    STDMETHODIMP_(ULONG) Release() {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) { delete this; return 0; }
        return r;
    }

    STDMETHODIMP SetServices(IServiceProvider* pSP) {
        if (!pSP) return E_POINTER;
        IShellBrowser* sb = nullptr;
        if (SUCCEEDED(pSP->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, (void**)&sb)) && sb) {
            HWND frame = nullptr;
            sb->GetWindow(&frame);
            HookFrame(frame, sb);
            sb->Release();
        }
        return S_OK;
    }

    STDMETHODIMP SetSite(IUnknown* site) {
        if (m_site) { m_site->Release(); m_site = nullptr; }
        m_site = site;
        if (site) {
            IShellBrowser* sb = nullptr;
            if (SUCCEEDED(site->QueryInterface(IID_IShellBrowser, (void**)&sb)) && sb) {
                HWND frame = nullptr;
                sb->GetWindow(&frame);
                HookFrame(frame, sb);
                sb->Release();
            } else {
                // Some hosts hand us a service provider instead of a browser.
                IServiceProvider* sp = nullptr;
                if (SUCCEEDED(site->QueryInterface(IID_IServiceProvider, (void**)&sp)) && sp) {
                    if (SUCCEEDED(sp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, (void**)&sb)) && sb) {
                        HWND frame = nullptr;
                        sb->GetWindow(&frame);
                        HookFrame(frame, sb);
                        sb->Release();
                    }
                    sp->Release();
                }
            }
        }
        return S_OK;
    }
    STDMETHODIMP GetSite(REFIID riid, void** ppv) {
        if (!m_site) return E_FAIL;
        return m_site->QueryInterface(riid, ppv);
    }

private:
    LONG m_ref = 1;
    IUnknown* m_site = nullptr;
};

// ---------- class factory ----------
class QTTabBarFactory : public IClassFactory {
public:
    QTTabBarFactory() { InterlockedIncrement(&g_lockCount); }
    ~QTTabBarFactory() { InterlockedDecrement(&g_lockCount); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IClassFactory)
            *ppv = static_cast<IClassFactory*>(this);
        return *ppv ? S_OK : E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return 1; }
    STDMETHODIMP_(ULONG) Release() { return 1; }

    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) {
        if (outer) return CLASS_E_NOAGGREGATION;
        QTTabBarLite* obj = new QTTabBarLite();
        HRESULT hr = obj->QueryInterface(riid, ppv);
        obj->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL) { return S_OK; }
};

// ---------- shared: open folder in a new tab of the active frame ----------
static void OpenInNewTab(const wchar_t* path) {
    if (!path || !path[0]) return;
    FrameCtx* fc = g_frame ? (FrameCtx*)GetPropW(g_frame, FRAME_PROP) : nullptr;
    if (!fc || !fc->strip) return;
    StripCtx* c = Strip_Get(fc->strip);
    if (!c || c->count >= MAX_TABS) return;
    TabInfo& t = c->tabs[c->count];
    lstrcpynW(t.path, path, 260);
    const wchar_t* name = PathFindFileNameW(path);
    lstrcpynW(t.title, (name && *name) ? name : path, 64);
    c->count++;
    c->active = c->count - 1;
    NavigateTab(fc, t.path);
    InvalidateRect(fc->strip, nullptr, TRUE);
}

// ---------- context-menu handler (right-click folder -> new tab) ----------
class QTTabMenu : public IShellExtInit, public IContextMenu {
public:
    QTTabMenu() { InterlockedIncrement(&g_lockCount); }
    ~QTTabMenu() { InterlockedDecrement(&g_lockCount); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IShellExtInit)
            *ppv = static_cast<IShellExtInit*>(this);
        else if (riid == IID_IContextMenu)
            *ppv = static_cast<IContextMenu*>(this);
        if (*ppv) { AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&m_ref); }
    STDMETHODIMP_(ULONG) Release() {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) { delete this; return 0; }
        return r;
    }

    // IShellExtInit: capture the clicked folder path.
    STDMETHODIMP Initialize(LPCITEMIDLIST pidlFolder, IDataObject* pdtobj,
                            HKEY hkeyProgID) {
        m_path[0] = 0;
        if (pidlFolder) {
            WCHAR buf[260] = {0};
            if (SHGetPathFromIDListW(pidlFolder, buf)) lstrcpynW(m_path, buf, 260);
        }
        if ((!m_path[0]) && pdtobj) {
            FORMATETC fe = {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
            STGMEDIUM st = {0};
            if (SUCCEEDED(pdtobj->GetData(&fe, &st)) && st.hGlobal) {
                HDROP h = (HDROP)st.hGlobal;
                UINT n = DragQueryFileW(h, 0, m_path, 260);
                if (n == 0 && DragQueryFileW(h, 0, nullptr, 0) == 0) {
                    // background drop: no file; leave empty
                }
                ReleaseStgMedium(&st);
            }
        }
        return S_OK;
    }

    STDMETHODIMP QueryContextMenu(HMENU hmenu, UINT index, UINT idCmd,
                                  UINT, UINT flags) {
        if (flags & CMF_DEFAULTONLY) return E_FAIL;
        const wchar_t* label = L"Open in new tab";
        InsertMenuW(hmenu, index, MF_STRING | MF_BYPOSITION, idCmd, label);
        m_idCmd = idCmd;
        return MAKE_HRESULT(SEVERITY_SUCCESS, 0, 1);
    }

    STDMETHODIMP InvokeCommand(LPCMINVOKECOMMANDINFO ici) {
        if (!ici || ici->cbSize == 0) return E_INVALIDARG;
        if (HIWORD(ici->lpVerb) != 0) return E_INVALIDARG; // only our verb 0
        if (m_path[0]) OpenInNewTab(m_path);
        return S_OK;
    }

    STDMETHODIMP GetCommandString(UINT_PTR, UINT uFlags, UINT*, LPSTR, UINT) {
        if (uFlags == GCS_HELPTEXT) return E_NOTIMPL;
        return E_NOTIMPL;
    }

private:
    LONG m_ref = 1;
    UINT m_idCmd = 0;
    wchar_t m_path[260] = {0};
};

// ---------- context-menu factory ----------
class QTTabMenuFactory : public IClassFactory {
public:
    QTTabMenuFactory() { InterlockedIncrement(&g_lockCount); }
    ~QTTabMenuFactory() { InterlockedDecrement(&g_lockCount); }
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IClassFactory)
            *ppv = static_cast<IClassFactory*>(this);
        return *ppv ? S_OK : E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return 1; }
    STDMETHODIMP_(ULONG) Release() { return 1; }
    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) {
        if (outer) return CLASS_E_NOAGGREGATION;
        QTTabMenu* obj = new QTTabMenu();
        HRESULT hr = obj->QueryInterface(riid, ppv);
        obj->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL) { return S_OK; }
};

// ---------- exports ----------
STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
    IClassFactory* f = nullptr;
    if (rclsid == CLSID_QTTabBarLite) f = new QTTabBarFactory();
    else if (rclsid == CLSID_QTTabMenu) f = new QTTabMenuFactory();
    else return CLASS_E_CLASSNOTAVAILABLE;
    HRESULT hr = f->QueryInterface(riid, ppv);
    f->Release();
    return hr;
}

STDAPI DllCanUnloadNow() {
    return g_lockCount == 0 ? S_OK : S_FALSE;
}

static void SetReg(HKEY root, const wchar_t* path, const wchar_t* name, const wchar_t* val) {
    HKEY k;
    if (RegCreateKeyExW(root, path, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        if (val)
            RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)val,
                           (DWORD)((wcslen(val) + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
}

STDAPI DllRegisterServer() {
    wchar_t mod[MAX_PATH]; GetModuleFileNameW(g_hInst, mod, MAX_PATH);
    wchar_t clsid[64]; StringFromGUID2(CLSID_QTTabBarLite, clsid, 64);
    wchar_t p[256];

    StringCchPrintfW(p, 256, L"CLSID\\%s", clsid);
    SetReg(HKEY_CLASSES_ROOT, p, nullptr, L"QTTabBarLite Shell Extension");

    StringCchPrintfW(p, 256, L"CLSID\\%s\\InprocServer32", clsid);
    SetReg(HKEY_CLASSES_ROOT, p, nullptr, mod);
    SetReg(HKEY_CLASSES_ROOT, p, L"ThreadingModel", L"Apartment");

    StringCchPrintfW(p, 256, L"CLSID\\%s\\AppID", clsid);
    SetReg(HKEY_CLASSES_ROOT, p, nullptr, clsid);

    StringCchPrintfW(p, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved\\%s", clsid);
    SetReg(HKEY_LOCAL_MACHINE, p, nullptr, L"QTTabBarLite");

    StringCchPrintfW(p, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ShellServiceObjects\\%s", clsid);
    SetReg(HKEY_LOCAL_MACHINE, p, nullptr, clsid);

    // Context-menu handler: register CLSID + hook onto folders.
    wchar_t mclsid[64]; StringFromGUID2(CLSID_QTTabMenu, mclsid, 64);
    StringCchPrintfW(p, 256, L"CLSID\\%s", mclsid);
    SetReg(HKEY_CLASSES_ROOT, p, nullptr, L"QTTabBarLite New Tab");
    StringCchPrintfW(p, 256, L"CLSID\\%s\\InprocServer32", mclsid);
    SetReg(HKEY_CLASSES_ROOT, p, nullptr, mod);
    SetReg(HKEY_CLASSES_ROOT, p, L"ThreadingModel", L"Apartment");
    // HKCU per-user context-menu registration (no admin).
    StringCchPrintfW(p, 256, L"Software\\Classes\\CLSID\\%s\\InprocServer32", mclsid);
    SetReg(HKEY_CURRENT_USER, p, nullptr, mod);
    SetReg(HKEY_CURRENT_USER, p, L"ThreadingModel", L"Apartment");
    StringCchPrintfW(p, 256, L"Software\\Classes\\Directory\\shellex\\ContextMenuHandlers\\QTTabBarLite");
    SetReg(HKEY_CURRENT_USER, p, nullptr, mclsid);
    StringCchPrintfW(p, 256, L"Software\\Classes\\Folder\\shellex\\ContextMenuHandlers\\QTTabBarLite");
    SetReg(HKEY_CURRENT_USER, p, nullptr, mclsid);
    StringCchPrintfW(p, 256, L"Software\\Classes\\Directory\\Background\\shellex\\ContextMenuHandlers\\QTTabBarLite");
    SetReg(HKEY_CURRENT_USER, p, nullptr, mclsid);
    return S_OK;
}

STDAPI DllUnregisterServer() {
    wchar_t clsid[64]; StringFromGUID2(CLSID_QTTabBarLite, clsid, 64);
    wchar_t mclsid[64]; StringFromGUID2(CLSID_QTTabMenu, mclsid, 64);
    wchar_t p[256];
    StringCchPrintfW(p, 256, L"CLSID\\%s", clsid);
    RegDeleteTreeW(HKEY_CLASSES_ROOT, p);
    StringCchPrintfW(p, 256, L"CLSID\\%s", mclsid);
    RegDeleteTreeW(HKEY_CLASSES_ROOT, p);
    StringCchPrintfW(p, 256, L"Software\\Classes\\CLSID\\%s", mclsid);
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    StringCchPrintfW(p, 256, L"Software\\Classes\\Directory\\shellex\\ContextMenuHandlers\\QTTabBarLite");
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    StringCchPrintfW(p, 256, L"Software\\Classes\\Folder\\shellex\\ContextMenuHandlers\\QTTabBarLite");
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    StringCchPrintfW(p, 256, L"Software\\Classes\\Directory\\Background\\shellex\\ContextMenuHandlers\\QTTabBarLite");
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    StringCchPrintfW(p, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved\\%s", clsid);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, p);
    StringCchPrintfW(p, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ShellServiceObjects\\%s", clsid);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, p);

    // Per-user (no-admin) registration locations.
    StringCchPrintfW(p, 256, L"Software\\Classes\\CLSID\\%s", clsid);
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    StringCchPrintfW(p, 256, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects\\%s", clsid);
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    StringCchPrintfW(p, 256, L"Software\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved\\%s", clsid);
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    StringCchPrintfW(p, 256, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ShellServiceObjects\\%s", clsid);
    RegDeleteTreeW(HKEY_CURRENT_USER, p);
    return S_OK;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = h;
        DisableThreadLibraryCalls(h);
    }
    return TRUE;
}
