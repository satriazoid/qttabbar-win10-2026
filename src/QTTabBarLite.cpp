#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <vector>
#include <string>

// {QTBA0001-0000-0000-0000-000000000001}
static const CLSID CLSID_QTTabBarLite =
    {0x71544241,0x0001,0x0000,{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01}};

static HINSTANCE g_hInst = nullptr;
static LONG g_lockCount = 0;

// ---------------- Tab strip window ----------------
static const wchar_t* TABSTRIP_CLASS = L"QTTabBarLiteTabStrip";

struct TabInfo { std::wstring title; };

struct StripCtx {
    HWND hwnd = nullptr;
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
    if (c->tabs.empty()) { c->active = 0; return; }
    if (c->active >= (int)c->tabs.size()) c->active = (int)c->tabs.size() - 1;
    InvalidateRect(c->hwnd, nullptr, TRUE);
}

static void Strip_DrawTab(HDC hdc, int x, int idx, bool active, StripCtx* c) {
    RECT r = {x, 0, x + c->tabW, c->tabH};
    HBRUSH bg = CreateSolidBrush(active ? RGB(0xF3,0xF3,0xF3) : RGB(0xE1,0xE1,0xE1));
    FillRect(hdc, &r, bg);
    DeleteObject(bg);
    // border
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(0xC8,0xC8,0xC8));
    HPEN old = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, r.left, r.bottom - 1, nullptr);
    LineTo(hdc, r.right, r.bottom - 1);
    SelectObject(hdc, old);
    DeleteObject(pen);
    // text
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(0x20,0x20,0x20));
    TextOutW(hdc, r.left + 8, (r.top + r.bottom)/2 - 8,
             c->tabs[idx].title.c_str(), (int)c->tabs[idx].title.size());
}

static LRESULT CALLBACK StripProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StripCtx* c = g_strip;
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
        // "+" button
        TextOutW(hdc, x + 6, 6, L"+", 1);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp);
        if (x < 4 + c->tabs.size() * c->tabW) {
            int idx = (x - 4) / c->tabW;
            if (idx >= 0 && idx < (int)c->tabs.size()) { c->active = idx; InvalidateRect(hwnd, nullptr, TRUE); }
        } else {
            c->tabs.push_back({L"New Tab"}); c->active = (int)c->tabs.size() - 1; InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    }
    case WM_MBUTTONDOWN: {
        int x = GET_X_LPARAM(lp);
        int idx = (x - 4) / c->tabW;
        Strip_CloseTab(c, idx);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void Strip_RegisterClass() {
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.lpfnWndProc = StripProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = TABSTRIP_CLASS;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
}

static HWND Strip_Create(HWND parent) {
    StripCtx* c = new StripCtx();
    g_strip = c;
    c->hwnd = CreateWindowExW(0, TABSTRIP_CLASS, L"", WS_CHILD | WS_VISIBLE,
                              0, 0, 400, c->tabH, parent, nullptr, g_hInst, nullptr);
    Strip_EnsureTab(c, L"C:\\");
    return c->hwnd;
}

// ---------------- Frame subclass (host Explorer window) ----------------
static WNDPROC g_origFrameProc = nullptr;
static HWND g_frame = nullptr;
static HWND g_stripHwnd = nullptr;

static LRESULT CALLBACK FrameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (g_stripHwnd) {
            RECT rc; GetClientRect(hwnd, &rc);
            MoveWindow(g_stripHwnd, 0, 0, rc.right, g_strip->tabH, TRUE);
        }
        break;
    case WM_NCDESTROY:
        if (g_stripHwnd) { DestroyWindow(g_stripHwnd); g_stripHwnd = nullptr; }
        if (g_strip) { delete g_strip; g_strip = nullptr; }
        SetWindowSubclass(hwnd, FrameProc, 1, 0); // keep; remove below
        RemoveWindowSubclass(hwnd, FrameProc, 1);
        g_origFrameProc = nullptr; g_frame = nullptr;
        break;
    }
    return CallWindowProc(g_origFrameProc, hwnd, msg, wp, lp);
}

static void HookFrame(HWND frame) {
    if (!frame || g_frame == frame) return;
    g_frame = frame;
    Strip_RegisterClass();
    g_stripHwnd = Strip_Create(frame);
    g_origFrameProc = (WNDPROC)GetWindowLongPtrW(frame, GWLP_WNDPROC);
    SetWindowSubclass(frame, FrameProc, 1, 0);
}

// ---------------- COM object ----------------
class QTTabBarLite : public IShellExtInit, public IObjectWithSite {
public:
    QTTabBarLite() { InterlockedIncrement(&g_lockCount); }
    ~QTTabBarLite() { InterlockedDecrement(&g_lockCount); }

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IShellExtInit) *ppv = static_cast<IShellExtInit*>(this);
        else if (riid == IID_IObjectWithSite) *ppv = static_cast<IObjectWithSite*>(this);
        return *ppv ? S_OK : E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&g_ref); }
    STDMETHODIMP_(ULONG) Release() { LONG r = InterlockedDecrement(&g_ref); if (r == 0) { delete this; return 0; } return r; }

    // IShellExtInit
    STDMETHODIMP Initialize(LPCITEMIDLIST, IDataObject*, HKEY) {
        return S_OK;
    }

    // IObjectWithSite
    STDMETHODIMP SetSite(IUnknown* site) {
        if (g_site) { g_site->Release(); g_site = nullptr; }
        g_site = site;
        if (site) {
            IShellBrowser* sb = nullptr;
            if (SUCCEEDED(site->QueryInterface(IID_IShellBrowser, (void**)&sb)) && sb) {
                HWND frame = nullptr;
                sb->GetWindow(&frame);
                sb->Release();
                if (frame) HookFrame(frame);
            }
        }
        return S_OK;
    }
    STDMETHODIMP GetSite(REFIID riid, void** ppv) {
        if (!g_site) return E_FAIL;
        return g_site->QueryInterface(riid, ppv);
    }

private:
    LONG g_ref = 1;
    IUnknown* g_site = nullptr;
};

// ---------------- Class factory ----------------
class QTTabBarFactory : public IClassFactory {
public:
    QTTabBarFactory() { InterlockedIncrement(&g_lockCount); }
    ~QTTabBarFactory() { InterlockedDecrement(&g_lockCount); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IClassFactory) *ppv = static_cast<IClassFactory*>(this);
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

// ---------------- Exports ----------------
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
    return S_OK;
}

STDAPI DllUnregisterServer() {
    wchar_t clsid[64]; StringFromGUID2(CLSID_QTTabBarLite, clsid, 64);
    wchar_t path[128]; StringCchPrintfW(path, 128, L"CLSID\\%s", clsid);
    RegDeleteTreeW(HKEY_CLASSES_ROOT, path);
    return S_OK;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_hInst = h;
    return TRUE;
}