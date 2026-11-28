#pragma once
#include <windows.h>

constexpr UINT WM_TRAYICON = WM_APP + 1;

class Tray {
public:
    bool create(HWND owner);
    void destroy();
    void updateTip(const wchar_t* text);
    // Rebuild the tray icon to reflect overlay enabled/disabled state.
    void setEnabled(bool enabled);

private:
    HWND owner_ = nullptr;
    UINT uid_ = 1;
    HICON icon_ = nullptr;
    HBITMAP colorBmp_ = nullptr;
    HBITMAP maskBmp_ = nullptr;
    bool added_ = false;
    bool enabled_ = true;
};
