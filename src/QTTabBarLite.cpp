#include <windows.h>
#include <tlhelp32.h>

namespace QTTabBarLite {

class QTTabBarLite : public IShellBrowser {
public:
    QTTabBarLite() = default;
    ~QTTabBarLite() override { /* cleanup */ }

    void RegisterServer() {
        // COM registration via DllRegisterServer (in-project .dll)
    }

    bool OnOpen(bool hWnd, WPARAM wParam, PWIND iMessage) { return true; }
    bool OnClose(bool hWnd, WPARAM wParam, PWIND iMessage) { return false; }
    bool OnTabChanged(UINT id) { return false; }
    bool OnTabDoubleClick(UINT id) { return false; }
    bool OnTabMiddleClick(UINT id) { return false; }
    bool OnNavPaneEnter(UINT id) { return false; }

private:
    void OpenExplorer() { /* open explorer.exe as host window */ }
    void ShowTabBar() { /* draw tab bar in WM_PAINT / CTkToolWindow */ }
};

#endif
