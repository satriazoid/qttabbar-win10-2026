#ifndef QTTABAR_LIGHTWEIGHT_H
#define QTTABAR_LIGHTWEIGHT_H

namespace QTTabBarLite {

class QTTabBarLite : public IShellBrowser {
public:
    QTTabBarLite();
    virtual ~QTTabBarLite();

    void RegisterServer();

    bool OnOpen(bool hWnd, WPARAM wParam, PWIND iMessage);
    bool OnClose(bool hWnd, WPARAM wParam, PWIND iMessage);
    bool OnTabChanged(UINT id);
    bool OnTabDoubleClick(UINT id);
    bool OnTabMiddleClick(UINT id);
    bool OnNavPaneEnter(UINT id);

private:
    void OpenExplorer();
    void ShowTabBar();

};

#endif
