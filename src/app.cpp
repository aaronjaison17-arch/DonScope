#include "app.h"
#include "settings.h"
#include "image.h"
#include "license.h"
#include "util.h"
#include <objbase.h>
#include <shellapi.h>

static const wchar_t* kRootClass = L"DonScopeRoot";
constexpr UINT WM_APP_OPEN = WM_APP + 100;

enum {
    IDM_TOGGLE_OVERLAY = 1, IDM_TOGGLE_CROSS, IDM_SETTINGS, IDM_EXIT
};

void App::createRoot() {
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = RootWndProc;
    wc.hInstance = hInst_;
    wc.lpszClassName = kRootClass;
    wc.hIcon = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
    wc.hIconSm = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
    RegisterClassExW(&wc);
    root_ = CreateWindowExW(0, kRootClass, L"DonScope", WS_OVERLAPPED,
                            0, 0, 0, 0, nullptr, nullptr, hInst_, this);
    if (root_) {
        HICON hIconBig = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
        HICON hIconSmall = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
        SendMessageW(root_, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
        SendMessageW(root_, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall);
    }
}

void App::rebindHotkeys() {
    hotkeys_.rebind(cfg_.hotToggleOverlay, cfg_.hotToggleCross, cfg_.hotResetPos, cfg_.hotNextPreset);
}

void App::loadInitialPng() {
    if (!cfg_.pngPath.empty()) loadPngFile(utf8ToWide(cfg_.pngPath));
}

void App::applyOverlay() {
    OverlayParams p;
    p.shape = cfg_.shape;
    p.color = cfg_.color;
    p.size = cfg_.size;
    p.thickness = cfg_.thickness;
    p.gap = cfg_.gap;
    p.opacity = cfg_.opacity;
    p.outline = cfg_.outline;
    p.outlineColor = cfg_.outlineColor;
    p.outlineThickness = cfg_.outlineThickness;
    p.centerPos = cfg_.centerPos;
    p.monitorIndex = cfg_.monitorIndex;
    p.posX = cfg_.posX;
    p.posY = cfg_.posY;
    p.png = png_.valid ? &png_ : nullptr;
    overlay_.update(p);
    overlay_.setVisible(cfg_.overlayEnabled && crosshairVisible_);
}

void App::onConfigChanged() {
    applyOverlay();
    rebindHotkeys();
    saveNow();
}

void App::saveNow() {
    if (!saveConfig(cfg_, cfgPath_)) {
        MessageBoxW(root_, L"DonScope failed to save its configuration. "
                     L"Settings may not persist across restarts.",
                    L"DonScope", MB_OK | MB_ICONWARNING);
    }
}

bool App::loadPngFile(const std::wstring& path) {
    RgbaImage img;
    if (!loadPng(path, img)) return false;
    png_ = std::move(img);
    cfg_.pngPath = wideToUtf8(path);
    return true;
}

void App::clearPng() {
    png_ = RgbaImage();
    cfg_.pngPath.clear();
    if (cfg_.shape == Shape::Png) cfg_.shape = Shape::CrossDot;
    onConfigChanged();
}

void App::toggleOverlay() {
    cfg_.overlayEnabled = !cfg_.overlayEnabled;
    tray_.setEnabled(cfg_.overlayEnabled);
    onConfigChanged();
}

void App::toggleCrosshairVisible() {
    crosshairVisible_ = !crosshairVisible_;
    applyOverlay();
}

void App::resetPosition() {
    cfg_.centerPos = true;
    cfg_.monitorIndex = 0;
    cfg_.posX = cfg_.posY = 0;
    onConfigChanged();
}

void App::nextPreset() {
    if (cfg_.presets.empty()) return;
    cfg_.activePreset = (cfg_.activePreset + 1) % (int)cfg_.presets.size();
    cfg_.applyPreset(cfg_.presets[cfg_.activePreset]);
    onConfigChanged();
}

void App::setLaunchOnStartup(bool on) {
    cfg_.launchOnStartup = on;
    HKEY hk;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &hk) == ERROR_SUCCESS) {
        if (on) {
            std::wstring path = moduleFileName(nullptr);
            std::wstring cmd = L"\"" + path + L"\"";
            RegSetValueExW(hk, L"DonScope", 0, REG_SZ, (const BYTE*)cmd.c_str(),
                           (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        } else {
            RegDeleteValueW(hk, L"DonScope");
        }
        RegCloseKey(hk);
    }
    saveNow();
}

void App::openSettings() {
    if (!settings_) {
        settings_ = new SettingsWindow(this);
        if (!settings_->create()) { delete settings_; settings_ = nullptr; return; }
    }
    settings_->show();
}

void App::closeSettingsToTray() {
    if (settings_) settings_->hideToTray();
}

void App::exitApp() {
    saveNow();
    if (root_) DestroyWindow(root_);
    else PostQuitMessage(0);
}

void App::showTrayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, IDM_TOGGLE_OVERLAY,
                cfg_.overlayEnabled ? L"Disable Overlay" : L"Enable Overlay");
    AppendMenuW(menu, MF_STRING, IDM_TOGGLE_CROSS,
                crosshairVisible_ ? L"Disable Crosshair" : L"Enable Crosshair");
    AppendMenuW(menu, MF_STRING, IDM_SETTINGS, L"Settings");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"Exit");

    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(root_);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, root_, nullptr);
    DestroyMenu(menu);
    if (cmd == IDM_TOGGLE_OVERLAY) toggleOverlay();
    else if (cmd == IDM_TOGGLE_CROSS) toggleCrosshairVisible();
    else if (cmd == IDM_SETTINGS) openSettings();
    else if (cmd == IDM_EXIT) exitApp();
}

LRESULT App::handleRoot(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TRAYICON:
            if ((UINT)lp == WM_LBUTTONUP || (UINT)lp == WM_LBUTTONDBLCLK) openSettings();
            else if ((UINT)lp == WM_RBUTTONUP) showTrayMenu();
            return 0;
        case WM_HOTKEY:
            switch (wp) {
                case 1: toggleOverlay(); break;
                case 2: toggleCrosshairVisible(); break;
                case 3: resetPosition(); break;
                case 4: nextPreset(); break;
            }
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_SETTINGCHANGE:
            overlay_.refresh();
            return 0;
        case WM_QUERYENDSESSION:
            saveNow();
            return TRUE;
        case WM_ENDSESSION:
            saveNow();
            return 0;
        case WM_APP_OPEN:
            openSettings();
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(root_, msg, wp, lp);
}

LRESULT CALLBACK App::RootWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CREATE) {
        auto* self = (App*)((CREATESTRUCTW*)lp)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        return 0;
    }
    auto* self = (App*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (self) return self->handleRoot(msg, wp, lp);
    return DefWindowProcW(h, msg, wp, lp);
}

int App::run() {
    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"Global\\DonScope_SingleInstance");
    if (mtx && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(kRootClass, nullptr)) PostMessageW(other, WM_APP_OPEN, 0, 0);
        CloseHandle(mtx);
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // License gate: require a valid, unexpired key before the app runs. Shows an
    // activation window when no valid key is stored; a cancelled activation
    // exits the process.
    if (!license::ensureActivated(hInst_)) {
        CoUninitialize();
        if (mtx) CloseHandle(mtx);
        return 0;
    }

    cfgPath_ = configFilePath();
    bool ok = false;
    cfg_ = loadConfig(cfgPath_, ok);

    if (!ok) {
        MessageBoxW(nullptr, L"DonScope could not read its configuration file. "
                     L"The file may be corrupted or unreadable. "
                     L"Default settings will be used.",
                    L"DonScope", MB_OK | MB_ICONWARNING);
    }

    createRoot();
    overlay_.create();
    tray_.create(root_);
    tray_.setEnabled(cfg_.overlayEnabled);
    hotkeys_.setOwner(root_);
    rebindHotkeys();
    loadInitialPng();
    applyOverlay();

    if (!cfg_.startMinimized) openSettings();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    int code = (int)msg.wParam;
    saveNow();
    hotkeys_.clearAll();
    tray_.destroy();
    overlay_.destroy();
    if (settings_) { settings_->destroy(); delete settings_; settings_ = nullptr; }
    CoUninitialize();
    if (mtx) CloseHandle(mtx);
    return code;
}
