#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WINVER
#define WINVER 0x0600
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <cstdlib>
#include <vector>
#include <string>

// {71544241-0001-0000-0000-000000000001}
static const CLSID CLSID_QTTabBarLite =
    {0x71544241,0x0001,0x0000,{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01}};

static HINSTANCE g_hInst = nullptr;
static volatile LONG g_lockCount = 0;

static void DbgLog(const char* s) {
    HANDLE f = CreateFileW(L"C:\\Temp\\qttl.log", FILE_APPEND_DATA,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    SetFilePointer(f, 0, nullptr, FILE_END);
    char buf[256];
    int n = 0;
    for (int i = 0; s[i] && i < 200; ++i) buf[n++] = s[i];
    buf[n++] = '\n';
    DWORD w = 0;
    WriteFile(f, buf, n, &w, nullptr);
    CloseHandle(f);
}

// ---------------- Config (Phase 3: minimal manual parser) ----------------
struct LiteConfig {
    int tabW = 120;
    int tabH = 29;
    COLORREF colorActive   = RGB(0xF3, 0xF3, 0xF3);
    COLORREF colorInactive = RGB(0xE1, 0xE1, 0xE1);
    bool loaded = false;
};
static LiteConfig g_cfg;

static int Cfg_GrabInt(const std::string& xml, const char* tag, bool* found) {
    if (found) *found = false;
    std::string open = "<"; open += tag; open += ">";
    size_t p = xml.find(open);
    if (p == std::string::npos) return 0;
    p += open.size();
    size_t e = xml.find('<', p);
    if (e == std::string::npos) return 0;
    if (found) *found = true;
    return atoi(xml.substr(p, e - p).c_str());
}

static void LoadConfig() {
    if (g_cfg.loaded) return;
    g_cfg.loaded = true;
    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(g_hInst, path, MAX_PATH)) return;
    if (!PathRemoveFileSpecW(path)) return;
    if (!PathAppendW(path, L"QTTabBarLiteConfig.xml")) return;

    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    char* buf = new char[65536];
    DWORD read = 0;
    BOOL ok = ReadFile(f, buf, 65535, &read, nullptr);
    CloseHandle(f);
    if (!ok) { delete[] buf; return; }
    buf[read] = 0;
    std::string xml(buf, read);
    delete[] buf;

    bool found = false;
    int w = Cfg_GrabInt(xml, "TabWidth", &found);
    if (found && w >= 40 && w <= 400) g_cfg.tabW = w;
    int h = Cfg_GrabInt(xml, "TabHeight", &found);
    if (found && h >= 16 && h <= 80) g_cfg.tabH = h;
    int ca = Cfg_GrabInt(xml, "ColorActive", &found);
    if (found) g_cfg.colorActive = (COLORREF)(DWORD)ca;
    int ci = Cfg_GrabInt(xml, "ColorInactive", &found);
    if (found) g_cfg.colorInactive = (COLORREF)(DWORD)ci;
}

// ---------------- Tab strip window ----------------
static const wchar_t* TABSTRIP_CLASS = L"QTTabBarLiteTabStrip";

struct TabInfo { std::wstring title; };

struct StripCtx {
    HWND hwnd = nullptr;
    HWND parent = nullptr;
    std::vector<TabInfo> tabs;
    int active = 0;
    int tabW = 120;
    int tabH = 29;
};

static StripCtx* g_strip = nullptr;

static void Strip_EnsureTab(StripCtx* c, const std::wstring& t) {
    if (c->tabs.empty()) { c->tabs.push_back({t}); c->active = 0; }
}

static void Strip_CloseTab(StripCtx* c, int idx) {
    if (idx < 0 || idx >= (int)c->tabs.size()) return;
    c->tabs.erase(c->tabs.begin() + idx);
    if (c->tabs.empty()) { c->active = 0; }
    else if (c->active >= (int)c->tabs.size()) { c->active = (int)c->tabs.size() - 1; }
    InvalidateRect(c->hwnd, nullptr, TRUE);
}

static void Strip_DrawTab(HDC hdc, int x, int idx, bool active, StripCtx* c) {
    RECT r = {x, 0, x + c->tabW, c->tabH};
    HBRUSH bg = CreateSolidBrush(active ? g_cfg.colorActive : g_cfg.colorInactive);
    FillRect(hdc, &r, bg);
    DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(0xC8,0xC8,0xC8));
    HPEN old = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, r.left, r.bottom - 1, nullptr);
    LineTo(hdc, r.right, r.bottom - 1);
    SelectObject(hdc, old);
    DeleteObject(pen);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0x20,0x20,0x20));
    TextOutW(hdc, r.left + 8, (r.top + r.bottom)/2 - 8,
             c->tabs[idx].title.c_str(), (int)c->tabs[idx].title.size());
}

static LRESULT CALLBACK StripProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StripCtx* c = (StripCtx*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!c) return DefWindowProcW(hwnd, msg, wp, lp);
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(0xFA,0xFA,0xFA));
        FillRect(hdc, &rc, bg); DeleteObject(bg);
        int x = 4;
        for (int i = 0; i < (int)c->tabs.size(); ++i) {
            Strip_DrawTab(hdc, x, i, i == c->active, c);
            x += c->tabW;
        }
        TextOutW(hdc, x + 6, 6, L"+", 1);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp);
        if (x < 4 + (int)c->tabs.size() * c->tabW) {
            int idx = (x - 4) / c->tabW;
            if (idx >= 0 && idx < (int)c->tabs.size()) {
                c->active = idx;
                InvalidateRect(hwnd, nullptr, TRUE);
            }
        } else {
            c->tabs.push_back({L"New Tab"});
            c->active = (int)c->tabs.size() - 1;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    }
    case WM_MBUTTONDOWN: {
        int x = GET_X_LPARAM(lp);
        if (x >= 4 && x < 4 + (int)c->tabs.size() * c->tabW)
            Strip_CloseTab(c, (x - 4) / c->tabW);
        return 0;
    }
    case WM_KEYDOWN: {
        if (wp == VK_TAB && (GetKeyState(VK_CONTROL) & 0x8000) && !c->tabs.empty()) {
            c->active = (c->active + 1) % (int)c->tabs.size();
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
        }
        break;
    }
    case WM_GETDLGCODE:
        return DLGC_WANTTAB | DLGC_WANTALLKEYS;
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void Strip_RegisterClass() {
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.lpfnWndProc = StripProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = TABSTRIP_CLASS;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    RegisterClassExW(&wc);
}

static HWND Strip_Create(HWND parent) {
    LoadConfig();
    StripCtx* c = new StripCtx();
    c->parent = parent;
    c->tabW = g_cfg.tabW;
    c->tabH = g_cfg.tabH;
    HWND hwnd = CreateWindowExW(0, TABSTRIP_CLASS, L"", WS_CHILD | WS_VISIBLE,
                                0, 0, 400, c->tabH, parent, nullptr, g_hInst, nullptr);
    if (!hwnd) { delete c; return nullptr; }
    c->hwnd = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)c);
    g_strip = c;
    Strip_EnsureTab(c, L"C:\\");
    return hwnd;
}

// ---------------- Frame subclass (host Explorer window) ----------------
struct FrameCtx {
    HWND frame = nullptr;
    HWND strip = nullptr;
    StripCtx* stripCtx = nullptr;
    WNDPROC origProc = nullptr;
};
static FrameCtx g_frame;

static const wchar_t* FRAME_PROP = L"QTTabBarLiteFrameCtx";

static LRESULT CALLBACK FrameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    FrameCtx* fc = (FrameCtx*)GetPropW(hwnd, FRAME_PROP);
    if (!fc) return CallWindowProcW((WNDPROC)GetWindowLongPtrW(hwnd, GWLP_WNDPROC),
                                    hwnd, msg, wp, lp);
    switch (msg) {
    case WM_SIZE:
        if (fc->strip && fc->stripCtx) {
            RECT rc; GetClientRect(hwnd, &rc);
            MoveWindow(fc->strip, 0, 0, rc.right, fc->stripCtx->tabH, TRUE);
        }
        break;
    case WM_NCDESTROY: {
        LRESULT r = CallWindowProcW(fc->origProc, hwnd, msg, wp, lp);
        if (fc->strip) { DestroyWindow(fc->strip); fc->strip = nullptr; }
        if (fc->stripCtx) {
            if (g_strip == fc->stripCtx) g_strip = nullptr;
            delete fc->stripCtx;
            fc->stripCtx = nullptr;
        }
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)fc->origProc);
        RemovePropW(hwnd, FRAME_PROP);
        if (g_frame.frame == hwnd) {
            g_frame.frame = nullptr;
            g_frame.strip = nullptr;
            g_frame.stripCtx = nullptr;
            g_frame.origProc = nullptr;
        }
        return r;
    }
    }
    return CallWindowProcW(fc->origProc, hwnd, msg, wp, lp);
}

static void HookFrame(HWND frame) {
    if (!frame || g_frame.frame == frame) return;
    if (g_frame.frame) {
        if (g_frame.origProc)
            SetWindowLongPtrW(g_frame.frame, GWLP_WNDPROC, (LONG_PTR)g_frame.origProc);
        RemovePropW(g_frame.frame, FRAME_PROP);
        g_frame.frame = nullptr;
        g_frame.strip = nullptr;
        g_frame.stripCtx = nullptr;
        g_frame.origProc = nullptr;
    }
    Strip_RegisterClass();
    g_frame.frame = frame;
    g_frame.strip = Strip_Create(frame);
    g_frame.stripCtx = g_strip;
    if (!g_frame.strip) { g_frame.frame = nullptr; return; }
    g_frame.origProc = (WNDPROC)GetWindowLongPtrW(frame, GWLP_WNDPROC);
    SetPropW(frame, FRAME_PROP, &g_frame);
    SetWindowLongPtrW(frame, GWLP_WNDPROC, (LONG_PTR)FrameProc);
}

// Explorer queries {FC4801A3-2BA9-11CF-A229-00AA003D7352} (0x3D trailing bytes)
// on this system. Accept both that and the canonical 0x3C form so SetSite fires.
static const GUID IID_IObjectWithSite_Lite = {
    0xFC4801A3,0x2BA9,0x11CF,{0xA2,0x29,0x00,0xAA,0x00,0x3D,0x73,0x52}
};
static const GUID IID_IObjectWithSite_Canon = {
    0xFC4801A3,0x2BA9,0x11CF,{0xA2,0x29,0x00,0xAA,0x00,0x3C,0x4B,0xC3}
};

class QTTabBarLite : public IShellExtInit, public IObjectWithSite {
public:
    QTTabBarLite() { InterlockedIncrement(&g_lockCount); }
    ~QTTabBarLite() { InterlockedDecrement(&g_lockCount); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        wchar_t g[64]; StringFromGUID2(riid, g, 64);
        char gb[64]; WideCharToMultiByte(CP_ACP, 0, g, -1, gb, 64, nullptr, nullptr);
        DbgLog("QI riid=");
        {
            char* p = gb; while (*p) p++;
            HANDLE f = CreateFileW(L"C:\\Temp\\qttl.log", FILE_APPEND_DATA,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                   OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f != INVALID_HANDLE_VALUE) {
                DWORD w = 0; WriteFile(f, gb, (DWORD)(p - gb), &w, nullptr);
                WriteFile(f, "\n", 1, &w, nullptr); CloseHandle(f);
            }
        }
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IShellExtInit) *ppv = static_cast<IShellExtInit*>(this);
        else if (riid == IID_IObjectWithSite_Lite || riid == IID_IObjectWithSite_Canon) *ppv = static_cast<IObjectWithSite*>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&m_ref); }
    STDMETHODIMP_(ULONG) Release() {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) { delete this; return 0; }
        return r;
    }

    STDMETHODIMP Initialize(LPCITEMIDLIST, IDataObject*, HKEY) {
        return S_OK;
    }

    STDMETHODIMP SetSite(IUnknown* site) {
        DbgLog(site ? "SetSite(site)" : "SetSite(null)");
        if (m_site) { m_site->Release(); m_site = nullptr; }
        m_site = site;
        if (m_site) m_site->AddRef();
        if (site) {
            IShellBrowser* sb = nullptr;
            HRESULT hr = site->QueryInterface(IID_IShellBrowser, (void**)&sb);
            if (SUCCEEDED(hr) && sb) {
                HWND frame = nullptr;
                sb->GetWindow(&frame);
                sb->Release();
                DbgLog("QI IShellBrowser OK -> HookFrame");
                if (frame) HookFrame(frame);
            } else {
                DbgLog("QI IShellBrowser FAILED");
            }
        }
        return S_OK;
    }
    STDMETHODIMP GetSite(REFIID riid, void** ppv) {
        if (!m_site) return E_FAIL;
        return m_site->QueryInterface(riid, ppv);
    }

private:
    volatile LONG m_ref = 1;
    IUnknown* m_site = nullptr;
}; // end class QTTabBarLite

// ---------------- Class factory ----------------
class QTTabBarFactory : public IClassFactory {
public:
    QTTabBarFactory() { InterlockedIncrement(&g_lockCount); }
    ~QTTabBarFactory() { InterlockedDecrement(&g_lockCount); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IClassFactory) *ppv = static_cast<IClassFactory*>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&m_ref); }
    STDMETHODIMP_(ULONG) Release() {
        LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) { delete this; return 0; }
        return r;
    }

    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) {
        if (outer) return CLASS_E_NOAGGREGATION;
        if (!ppv) return E_POINTER;
        QTTabBarLite* obj = new QTTabBarLite();
        HRESULT hr = obj->QueryInterface(riid, ppv);
        obj->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL inc) {
        if (inc) InterlockedIncrement(&g_lockCount);
        else InterlockedDecrement(&g_lockCount);
        return S_OK;
    }

private:
    volatile LONG m_ref = 1;
};

// ---------------- Exports ----------------
STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
    DbgLog("DllGetClassObject");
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
        if (val) RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)val, (DWORD)((wcslen(val)+1)*sizeof(wchar_t)));
        RegCloseKey(k);
    }
}

STDAPI DllRegisterServer() {
    wchar_t mod[MAX_PATH]; GetModuleFileNameW(g_hInst, mod, MAX_PATH);
    wchar_t clsid[64]; StringFromGUID2(CLSID_QTTabBarLite, clsid, 64);
    wchar_t path[128]; StringCchPrintfW(path, 128, L"CLSID\\%s", clsid);
    SetReg(HKEY_CLASSES_ROOT, path, nullptr, L"QTTabBarLite Shell Extension");
    StringCchPrintfW(path, 128, L"CLSID\\%s\\InprocServer32", clsid);
    SetReg(HKEY_CLASSES_ROOT, path, nullptr, mod);
    SetReg(HKEY_CLASSES_ROOT, path, L"ThreadingModel", L"Apartment");
    StringCchPrintfW(path, 128, L"CLSID\\%s", clsid);
    SetReg(HKEY_CLASSES_ROOT, path, L"AppID", L"{71544241-0001-0000-0000-000000000001}");
    // Mark approved so Explorer will load the shell extension.
    SetReg(HKEY_LOCAL_MACHINE,
           L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved",
           clsid, L"QTTabBarLite");
    // Load trigger: ShellServiceObjects loads the DLL into Explorer at startup.
    StringCchPrintfW(path, 128,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ShellServiceObjects\\{%s}", clsid);
    SetReg(HKEY_LOCAL_MACHINE, path, nullptr, L"QTTabBarLite");
    return S_OK;
}

STDAPI DllUnregisterServer() {
    wchar_t clsid[64]; StringFromGUID2(CLSID_QTTabBarLite, clsid, 64);
    wchar_t path[128]; StringCchPrintfW(path, 128, L"CLSID\\%s", clsid);
    RegDeleteTreeW(HKEY_CLASSES_ROOT, path);
    RegDeleteKeyValueW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved", clsid);
    StringCchPrintfW(path, 128,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ShellServiceObjects\\{%s}", clsid);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, path);
    return S_OK;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_hInst = h; DbgLog("DllMain ATTACH"); }
    else if (reason == DLL_PROCESS_DETACH) DbgLog("DllMain DETACH");
    return TRUE;
}