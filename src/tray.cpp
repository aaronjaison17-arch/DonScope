#include "tray.h"
#include <windows.h>

// The tray icon intentionally uses the exact same application icon resource
// (DonScope.ico, id 101) as the window/taskbar icon so the notification-area
// icon is visually identical to the taskbar icon. The enabled/disabled state is
// conveyed through the tooltip text only.
static HICON loadAppIcon() {
    return LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101));
}

bool Tray::create(HWND owner) {
    owner_ = owner;
    icon_ = loadAppIcon();

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = owner_;
    nid.uID = uid_;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = icon_;
    wcscpy_s(nid.szTip, L"DonScope");
    added_ = Shell_NotifyIconW(NIM_ADD, &nid) == TRUE;
    return added_;
}

void Tray::updateTip(const wchar_t* text) {
    if (!added_) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = owner_;
    nid.uID = uid_;
    wcscpy_s(nid.szTip, text ? text : L"DonScope");
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void Tray::setEnabled(bool enabled) {
    enabled_ = enabled;
    // Keep the exact same icon; only the tooltip reflects the state.
    updateTip(enabled ? L"DonScope" : L"DonScope (overlay disabled)");
}

void Tray::destroy() {
    if (added_) {
        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(nid);
        nid.hWnd = owner_;
        nid.uID = uid_;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        added_ = false;
    }
    // icon_ is a shared application icon (LoadIcon); do not destroy it.
    icon_ = nullptr;
    if (colorBmp_) { DeleteObject(colorBmp_); colorBmp_ = nullptr; }
    if (maskBmp_) { DeleteObject(maskBmp_); maskBmp_ = nullptr; }
}