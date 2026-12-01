#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <strsafe.h>
#include <string>
#include <vector>
#include <cstdlib>
#include <cerrno>

// {71544241-0001-0000-0000-000000000001}
static const CLSID CLSID_QTTabBarLite =
    {0x71544241,0x0001,0x0000,{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01}};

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
    COLORREF colorActive   = RGB(0xF3,0xF3,0xF3);
    COLORREF colorInactive = RGB(0xE1,0xE1,0xE1);
    bool loaded = false;
};
static Cfg g_cfg;

static bool GrabInt(const std::string& s, const char* tag, int* out) {
    std::string open = std::string("<") + tag + ">";
    size_t a = s.find(open); if (a == std::string::npos) return false;
    a += open.size();
    size_t b = s.find('<', a); if (b == std::string::npos) b = s.size();
    errno = 0;
    long n = strtol(s.substr(a, b - a).c_str(), nullptr, 10);
    if (errno) return false;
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
    if (sz == INVALID_FILE_SIZE || sz > 65535) { CloseHandle(h); return; }

    std::string buf; buf.resize(sz);
    DWORD rd = 0;
    BOOL ok = ReadFile(h, buf.data(), sz, &rd, nullptr);
    CloseHandle(h);
    if (!ok) return;
    buf.resize(rd);

    int v;
    if (GrabInt(buf, "TabWidth", &v) && v >= 40 && v <= 400) g_cfg.tabW = v;
    if (GrabInt(buf, "TabHeight", &v) && v >= 16 && v <= 80) g_cfg.tabH = v;
    if (GrabInt(buf, "ColorActive", &v))   g_cfg.colorActive = (COLORREF)v;
    if (GrabInt(buf, "ColorInactive", &v)) g_cfg.colorInactive = (COLORREF)v;
}

// ---------- strip ----------
static const wchar_t* STRIP_CLASS = L"QTTabBarLiteTabStrip";
struct TabInfo { std::wstring title; };
struct StripCtx {
    std::vector<TabInfo> tabs;
    int active = 0;
};

static StripCtx* Strip_Get(HWND h) { return (StripCtx*)GetWindowLongPtrW(h, GWLP_USERDATA); }

static void Strip_Paint(HWND hwnd, StripCtx* c) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc; GetClientRect(hwnd, &rc);
    HBRUSH bg = CreateSolidBrush(RGB(0xFA,0xFA,0xFA));
    FillRect(hdc, &rc, bg); DeleteObject(bg);
    int x = 4;
    for (int i = 0; i < (int)c->tabs.size(); ++i) {
        RECT r = {x, 0, x + g_cfg.tabW, g_cfg.tabH};
        HBRUSH b = CreateSolidBrush(i == c->active ? g_cfg.colorActive : g_cfg.colorInactive);
        FillRect(hdc, &r, b); DeleteObject(b);
        HPEN p = CreatePen(PS_SOLID, 1, RGB(0xC8,0xC8,0xC8));
        HPEN op = (HPEN)SelectObject(hdc, p);
        MoveToEx(hdc, r.left, r.bottom - 1, nullptr);
        LineTo(hdc, r.right, r.bottom - 1);
        SelectObject(hdc, op); DeleteObject(p);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(0x20,0x20,0x20));
        TextOutW(hdc, r.left + 8, r.top + (g_cfg.tabH - 16) / 2,
                 c->tabs[i].title.c_str(), (int)c->tabs[i].title.size());
        x += g_cfg.tabW;
    }
    SetBkMode(hdc, TRANSPARENT); SetTextColor(hdc, RGB(0x20,0x20,0x20));
    TextOutW(hdc, x + 6, 6, L"+", 1);
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK StripProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StripCtx* c = Strip_Get(hwnd);
    switch (msg) {
    case WM_PAINT: if (c) Strip_Paint(hwnd, c); return 0;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    case WM_KEYDOWN:
        if (!c) break;
        if ((GetKeyState(VK_CONTROL) & 0x8000) && wp == VK_TAB && c->tabs.size() > 1) {
            c->active = (c->active + 1) % (int)c->tabs.size();
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (!c) break; {
            int x = GET_X_LPARAM(lp);
            if (x < 4 + (int)c->tabs.size() * g_cfg.tabW) {
                int idx = (x - 4) / g_cfg.tabW;
                if (idx >= 0 && idx < (int)c->tabs.size()) {
                    c->active = idx; InvalidateRect(hwnd, nullptr, TRUE);
                }
            } else {
                c->tabs.push_back({L"New Tab"});
                c->active = (int)c->tabs.size() - 1;
                InvalidateRect(hwnd, nullptr, TRUE);
            }
        }
        return 0;
    case WM_MBUTTONDOWN:
        if (!c) break; {
            int idx = (GET_X_LPARAM(lp) - 4) / g_cfg.tabW;
            if (idx >= 0 && idx < (int)c->tabs.size()) {
                c->tabs.erase(c->tabs.begin() + idx);
                if (c->tabs.empty()) c->active = 0;
                else if (c->active >= (int)c->tabs.size()) c->active = (int)c->tabs.size() - 1;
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
    RegisterClassExW(&wc);
}

static HWND Strip_Create(HWND parent) {
    StripCtx* c = new StripCtx();
    c->tabs.push_back({L"C:\\"});
    HWND h = CreateWindowExW(0, STRIP_CLASS, L"", WS_CHILD | WS_VISIBLE,
                             0, 0, 400, g_cfg.tabH, parent, nullptr, g_hInst, nullptr);
    if (h) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)c);
    return h;
}

// ---------- frame subclass ----------
static const wchar_t* FRAME_PROP = L"QTTabBarLiteFrameCtx";
struct FrameCtx {
    HWND frame = nullptr;
    HWND strip = nullptr;
    int subId = 1;
    FrameCtx* next = nullptr;
};

static HWND g_frame = nullptr;
static FrameCtx* g_frameList = nullptr;

static HHOOK g_keyboardHook = nullptr;
static void UninstallKeyboardHook();

static LRESULT CALLBACK FrameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                  UINT_PTR /*idSubclass*/, DWORD_PTR /*refData*/) {
    FrameCtx* fc = (FrameCtx*)GetPropW(hwnd, FRAME_PROP);
    if (!fc) return DefSubclassProc(hwnd, msg, wp, lp);
    if (msg == WM_SIZE && fc->strip) {
        RECT rc; GetClientRect(hwnd, &rc);
        MoveWindow(fc->strip, 0, 0, rc.right, g_cfg.tabH, TRUE);
    } else if (msg == WM_NCDESTROY) {
        if (fc->strip) DestroyWindow(fc->strip);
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
            if (c && c->tabs.size() > 1) {
                bool back = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                int n = (int)c->tabs.size();
                c->active = back ? (c->active - 1 + n) % n : (c->active + 1) % n;
                InvalidateRect(fc->strip, nullptr, TRUE);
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

static void HookFrame(HWND frame) {
    if (!frame) return;
    if (GetPropW(frame, FRAME_PROP)) return; // already hooked
    Cfg_Load();
    Strip_RegisterClass();
    FrameCtx* fc = new FrameCtx();
    fc->frame = frame;
    fc->strip = Strip_Create(frame);
    fc->next = g_frameList;
    g_frameList = fc;
    SetPropW(frame, FRAME_PROP, fc);
    SetWindowSubclass(frame, FrameProc, fc->subId, 0);
    g_frame = frame;
    InstallKeyboardHook();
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
            sb->Release();
            HookFrame(frame);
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
                sb->Release();
                HookFrame(frame);
            } else {
                // Some hosts hand us a service provider instead of a browser.
                IServiceProvider* sp = nullptr;
                if (SUCCEEDED(site->QueryInterface(IID_IServiceProvider, (void**)&sp)) && sp) {
                    if (SUCCEEDED(sp->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, (void**)&sb)) && sb) {
                        HWND frame = nullptr;
                        sb->GetWindow(&frame);
                        sb->Release();
                        HookFrame(frame);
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

// ---------- exports ----------
STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
    if (rclsid != CLSID_QTTabBarLite) return CLASS_E_CLASSNOTAVAILABLE;
    QTTabBarFactory* f = new QTTabBarFactory();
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
    return S_OK;
}

STDAPI DllUnregisterServer() {
    wchar_t clsid[64]; StringFromGUID2(CLSID_QTTabBarLite, clsid, 64);
    wchar_t p[256];
    StringCchPrintfW(p, 256, L"CLSID\\%s", clsid);
    RegDeleteTreeW(HKEY_CLASSES_ROOT, p);
    StringCchPrintfW(p, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved\\%s", clsid);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, p);
    StringCchPrintfW(p, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ShellServiceObjects\\%s", clsid);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, p);
    return S_OK;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = h;
        DisableThreadLibraryCalls(h);
    }
    return TRUE;
}
