#pragma once
#include <windows.h>
#include <string>
#include "config.h"
#include "raster.h"
#include "overlay.h"
#include "tray.h"
#include "hotkeys.h"

class SettingsWindow;

class App {
public:
    explicit App(HINSTANCE h) : hInst_(h) {}
    int run();

    Config& config() { return cfg_; }
    const RgbaImage* png() { return png_.valid ? &png_ : nullptr; }
    bool pngLoaded() const { return png_.valid; }

    // UI -> app notifications
    void onConfigChanged();   // apply overlay + save + rebind hotkeys
    void applyOverlay();      // update overlay only (live preview / drag)
    void saveNow();
    bool loadPngFile(const std::wstring& path);
    void clearPng();

    void toggleOverlay();
    void toggleCrosshairVisible();
    void resetPosition();
    void nextPreset();
    void setLaunchOnStartup(bool on);

    void openSettings();
    void closeSettingsToTray();
    void exitApp();

    void showTrayMenu();
    HWND root() const { return root_; }

private:
    static LRESULT CALLBACK RootWndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handleRoot(UINT, WPARAM, LPARAM);
    void createRoot();
    void updateOverlay();
    void rebindHotkeys();
    void loadInitialPng();
    void toggleStartup();

    HINSTANCE hInst_ = nullptr;
    HWND root_ = nullptr;
    Config cfg_;
    Overlay overlay_;
    Tray tray_;
    Hotkeys hotkeys_;
    RgbaImage png_;
    SettingsWindow* settings_ = nullptr;
    bool crosshairVisible_ = true;
    std::wstring cfgPath_;
};