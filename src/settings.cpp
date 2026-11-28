#include "settings.h"
#include "app.h"
#include "overlay.h"
#include "util.h"
#include "image.h"
#include <commdlg.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef GET_X
#define GET_X(lp) ((int)(short)LOWORD(lp))
#define GET_Y(lp) ((int)(short)HIWORD(lp))
#endif

// ---- design-unit constants (scaled by scale_ at use sites) ----------------
static const int SIDEBAR_W_EXP = 224;
static const int SIDEBAR_W_COL = 68;
static const int PAD          = 22;
static const int GAP          = 14;
static const int NAV_H        = 44;
static const int NAV_GAP      = 6;
static const int CARD_RAD     = 12;

enum {
    NAV_DASH = 100, NAV_CROSS, NAV_POS, NAV_SET, BTN_COLLAPSE = 110,
    D_TOGGLE = 200, D_QUICK_EDITOR, D_QUICK_RESET,
    C_SHAPE = 300, C_COLOR, C_SIZE, C_THICK, C_GAP, C_OPACITY,
    C_OUTLINE, C_OUTCOLOR, C_OUTTHICK, C_PNG_BROWSE, C_PNG_CLEAR,
    P_MONITOR = 400, P_CENTER, P_RESET,
    S_STARTUP = 500, S_MINIMIZED,
    S_HOT_OVL = 510, S_HOT_CROSS, S_HOT_RESET, S_HOT_PRESET,
    S_PRESET_COMBO = 520, S_PRESET_NEW, S_PRESET_RENAME, S_PRESET_DELETE,
    S_RESTORE = 530, S_EXIT, S_ABOUT = 540,
    G_ADD = 550, G_OPENFOLDER = 551,
    VAL_OFFSET = 10000
};

static const wchar_t* kClass = L"DonScopeSettings";

// Formats a slider's numeric value for display. Opacity is shown as a percentage.
static std::wstring valueText(int id, int value) {
    if (id == C_OPACITY) return std::to_wstring(value) + L"%";
    return std::to_wstring(value);
}

static const wchar_t* kPageTitle[4] = { L"Dashboard", L"Crosshair", L"Position", L"Settings" };
static const wchar_t* kPageDesc[4] = {
    L"Welcome to DonScope. Your crosshair overlay is ready.",
    L"Fine-tune the appearance of your crosshair.",
    L"Choose where your crosshair is displayed.",
    L"Application preferences, hotkeys and presets."
};

static bool inRect(RECT r, int x, int y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

// ===========================================================================
// Construction / teardown
// ===========================================================================
bool SettingsWindow::create() {
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kClass;
    wc.hbrBackground = nullptr;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
    wc.hIconSm = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
    RegisterClassExW(&wc);

    HDC screen = GetDC(nullptr);
    int dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    scale_ = dpi / 96.0f;
    if (scale_ < 0.75f) scale_ = 0.75f;
    if (scale_ > 3.0f) scale_ = 3.0f;

    bgBrush_ = CreateSolidBrush(ui::rgb(ui::COL_CARD2));
    loadArtwork();

    int defW = sx(1060), defH = sx(740);
    hwnd_ = CreateWindowExW(0, kClass, L"DonScope",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, defW, defH,
                            nullptr, nullptr, wc.hInstance, this);
    if (!hwnd_) return false;

    UINT dpiWnd = 96;
#if (_WIN32_WINNT >= _WIN32_WINNT_WINBLUE)
    if (auto fn = (UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"))
        dpiWnd = fn(hwnd_);
#endif
    scale_ = dpiWnd / 96.0f;
    if (scale_ < 0.75f) scale_ = 0.75f;
    if (scale_ > 3.0f) scale_ = 3.0f;

    createFonts();
    applyDarkCaption();

    HICON hIconBig = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
    HICON hIconSmall = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall);

    restorePlacement();
    buildPage();
    return true;
}

void SettingsWindow::createFonts() {
    auto mk = [&](int px, int weight) {
        return CreateFontW(-MulDiv(px, (int)(scale_ * 96.0f + 0.5f), 96), 0, 0, 0, weight,
                           0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    };
    if (font_) DeleteObject(font_);
    if (fontBold_) DeleteObject(fontBold_);
    if (fontTitle_) DeleteObject(fontTitle_);
    if (fontSmall_) DeleteObject(fontSmall_);
    font_ = mk(14, FW_NORMAL);
    fontBold_ = mk(14, FW_SEMIBOLD);
    fontTitle_ = mk(22, FW_SEMIBOLD);
    fontSmall_ = mk(12, FW_NORMAL);
}

void SettingsWindow::applyDarkCaption() {
    if (!hwnd_) return;
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd_, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    DwmSetWindowAttribute(hwnd_, 19 /*older builds*/, &dark, sizeof(dark));
    COLORREF cap = ui::rgb(0x0B0B10);
    COLORREF txt = ui::rgb(ui::COL_TEXT);
    COLORREF brd = ui::rgb(ui::COL_BORDER);
    DwmSetWindowAttribute(hwnd_, 35 /*DWMWA_CAPTION_COLOR*/, &cap, sizeof(cap));
    DwmSetWindowAttribute(hwnd_, 36 /*DWMWA_TEXT_COLOR*/, &txt, sizeof(txt));
    DwmSetWindowAttribute(hwnd_, 34 /*DWMWA_BORDER_COLOR*/, &brd, sizeof(brd));
}

void SettingsWindow::restorePlacement() {
    Config& c = app_->config();
    if (c.winPlaced && c.winW > sx(400) && c.winH > sx(300)) {
        SetWindowPos(hwnd_, nullptr, c.winX, c.winY, c.winW, c.winH, SWP_NOZORDER);
        if (c.winMaximized) ShowWindow(hwnd_, SW_MAXIMIZE);
    } else {
        // Center on the primary monitor work area.
        RECT wa{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        int w = sx(1060), h = sx(740);
        if (w > wa.right - wa.left) w = (wa.right - wa.left) * 9 / 10;
        if (h > wa.bottom - wa.top) h = (wa.bottom - wa.top) * 9 / 10;
        int x = wa.left + ((wa.right - wa.left) - w) / 2;
        int y = wa.top + ((wa.bottom - wa.top) - h) / 2;
        SetWindowPos(hwnd_, nullptr, x, y, w, h, SWP_NOZORDER);
    }
}

void SettingsWindow::persistPlacement() {
    if (!hwnd_ || !app_) return;
    Config& c = app_->config();
    RECT wr{}; GetWindowRect(hwnd_, &wr);
    c.winX = wr.left; c.winY = wr.top;
    c.winW = wr.right - wr.left; c.winH = wr.bottom - wr.top;
    c.winMaximized = IsZoomed(hwnd_) != 0;
    c.winPlaced = true;
    app_->saveNow();
}

void SettingsWindow::loadArtwork() {
    const wchar_t* candidates[] = {
        L"settings_bg.png", L"../src/settings_bg.png", L"src/settings_bg.png",
    };
    for (const wchar_t* cand : candidates)
        if (loadPng(cand, art_)) return;
    wchar_t exeDir[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exeDir, (DWORD)std::size(exeDir));
    wchar_t* slash = wcsrchr(exeDir, L'\\');
    if (slash) { *(slash + 1) = L'\0'; loadPng(std::wstring(exeDir) + L"settings_bg.png", art_); }
}

void SettingsWindow::destroy() {
    persistPlacement();
    clearDynamic();
    if (editX_) { DestroyWindow(editX_); editX_ = nullptr; }
    if (editY_) { DestroyWindow(editY_); editY_ = nullptr; }
    if (editPreset_) { DestroyWindow(editPreset_); editPreset_ = nullptr; }
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    if (font_) { DeleteObject(font_); font_ = nullptr; }
    if (fontBold_) { DeleteObject(fontBold_); fontBold_ = nullptr; }
    if (fontTitle_) { DeleteObject(fontTitle_); fontTitle_ = nullptr; }
    if (fontSmall_) { DeleteObject(fontSmall_); fontSmall_ = nullptr; }
    if (bgBrush_) { DeleteObject(bgBrush_); bgBrush_ = nullptr; }
    if (heroDib_) { DeleteObject(heroDib_); heroDib_ = nullptr; }
    heroStorage_.clear();
    art_ = RgbaImage();
}

void SettingsWindow::show() {
    if (!hwnd_) return;
    visible_ = true;
    buildPage();
    SetWindowPos(hwnd_, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd_);
}

void SettingsWindow::hideToTray() {
    visible_ = false;
    openCombo_ = -1;
    persistPlacement();
    if (hwnd_ && IsWindow(hwnd_)) ShowWindow(hwnd_, SW_HIDE);
}

void SettingsWindow::refreshFromConfig() {
    if (hwnd_) buildPage();
}

void SettingsWindow::clearDynamic() {
    if (editX_) ShowWindow(editX_, SW_HIDE);
    if (editY_) ShowWindow(editY_, SW_HIDE);
    if (editPreset_) ShowWindow(editPreset_, SW_HIDE);
}

// ===========================================================================
// Widget builders (device-pixel coordinates)
// ===========================================================================
int SettingsWindow::addLabel(int id, int x, int y, int w, int h, const std::wstring& text) {
    ui::Widget g; g.type = ui::WType::Label; g.id = id; g.text = text;
    ui::setRect(g, x, y, w, h); widgets_.push_back(g); return (int)widgets_.size() - 1;
}
int SettingsWindow::addButton(int id, int x, int y, int w, int h, const std::wstring& text) {
    ui::Widget g; g.type = ui::WType::Button; g.id = id; g.text = text;
    ui::setRect(g, x, y, w, h); widgets_.push_back(g); return (int)widgets_.size() - 1;
}
int SettingsWindow::addToggle(int id, int x, int y, int w, bool on, const std::wstring& text) {
    ui::Widget g; g.type = ui::WType::Toggle; g.id = id; g.on = on; g.text = text;
    ui::setRect(g, x, y, w, sx(28)); widgets_.push_back(g); return (int)widgets_.size() - 1;
}
int SettingsWindow::addSlider(int id, int x, int y, int w, int vmin, int vmax, int value) {
    ui::Widget g; g.type = ui::WType::Slider; g.id = id; g.vmin = vmin; g.vmax = vmax; g.value = value;
    ui::setRect(g, x, y, w, sx(22)); widgets_.push_back(g); return (int)widgets_.size() - 1;
}
int SettingsWindow::addColor(int id, int x, int y, int w, uint32_t color, const std::wstring& text) {
    ui::Widget g; g.type = ui::WType::Color; g.id = id; g.color = color; g.text = text;
    ui::setRect(g, x, y, w, sx(32)); widgets_.push_back(g); return (int)widgets_.size() - 1;
}
int SettingsWindow::addCombo(int id, int x, int y, int w, std::vector<std::wstring> items, int sel) {
    ui::Widget g; g.type = ui::WType::Combo; g.id = id; g.items = std::move(items); g.sel = sel;
    ui::setRect(g, x, y, w, sx(32)); widgets_.push_back(g); return (int)widgets_.size() - 1;
}

int SettingsWindow::findWidget(int id) const {
    for (int i = 0; i < (int)widgets_.size(); ++i) if (widgets_[i].id == id) return i;
    return -1;
}
bool SettingsWindow::widgetOn(int id) const {
    int i = findWidget(id); return i >= 0 ? widgets_[i].on : false;
}

// ===========================================================================
// Page construction + responsive layout
// ===========================================================================
void SettingsWindow::buildPage() {
    widgets_.clear();
    cards_.clear();
    // Reserve to avoid repeated heap growth on every rebuild (scroll/resize).
    widgets_.reserve(64);
    cards_.reserve(8);
    building_ = true;
    openCombo_ = -1;
    dragSlider_ = -1;
    captureSlot_ = -1;
    captureHotSlot_ = -1;
    hotkeyCapturing_ = false;
    hoverCard_ = -1;
    heroRect_ = {};

    Config& c = app_->config();
    RECT cr; GetClientRect(hwnd_, &cr);
    int cw = cr.right, ch = cr.bottom;

    sidebarW_ = sx(collapsed_ ? SIDEBAR_W_COL : SIDEBAR_W_EXP);
    if (sidebarW_ < sx(SIDEBAR_W_COL)) sidebarW_ = sx(SIDEBAR_W_COL);

    // ---- sidebar: collapse toggle + nav ----
    addButton(BTN_COLLAPSE, sidebarW_ - sx(42), sx(12), sx(30), sx(30), L"");
    struct Nav { int id; const wchar_t* t; int page; ui::Icon ic; };
    Nav navs[4] = {
        { NAV_DASH, L"Dashboard", 0, ui::Icon::Dashboard },
        { NAV_CROSS, L"Crosshair", 1, ui::Icon::Crosshair },
        { NAV_POS, L"Position", 2, ui::Icon::Position },
        { NAV_SET, L"Settings", 3, ui::Icon::Settings },
    };
    int navY = sx(58);
    for (int i = 0; i < 4; ++i) {
        int idx = addButton(navs[i].id, sx(10), navY, sidebarW_ - sx(20), sx(NAV_H), navs[i].t);
        widgets_[idx].pressed = (navs[i].page == page_);
        navY += sx(NAV_H) + sx(NAV_GAP);
    }
    addLabel(0, sx(18), ch - sx(28), sidebarW_ - sx(24), sx(16), L"v1.0");

    // Always-visible live crosshair preview at the bottom of the sidebar so the
    // crosshair is visible on every page (not only the Crosshair tab).
    sidePreviewRect_ = {};
    if (!collapsed_) {
        int sz = sidebarW_ - 2 * sx(16);
        int sy = ch - sx(28) - sz - sx(14);
        if (sy > sx(120)) sidePreviewRect_ = { sx(16), sy, sx(16) + sz, sy + sz };
    }

    // ---- content geometry ----
    contentX_ = sidebarW_ + sx(PAD);
    contentW_ = cw - sidebarW_ - 2 * sx(PAD);
    if (contentW_ < sx(220)) contentW_ = sx(220);
    contentTop_ = sx(PAD) - scrollY_;
    int Y = contentTop_ + sx(58); // leave room for page title + subtitle
    int ix = contentX_ + sx(16);
    int iw = contentW_ - sx(32);

    auto beginCard = [&](const std::wstring& title, const std::wstring& desc, ui::Icon icon,
                         bool expandable, bool expanded) -> int {
        Card cd; cd.title = title; cd.desc = desc; cd.icon = icon;
        cd.expandable = expandable; cd.expanded = expanded;
        int idx = (int)cards_.size(); cards_.push_back(cd);
        int top = Y;
        Y += sx(desc.empty() ? 44 : 54);
        cards_[idx].rc = { contentX_, top, contentX_ + contentW_, Y };
        return idx;
    };
    auto endCard = [&](int idx) {
        Y += sx(8);
        cards_[idx].rc.bottom = Y;
        Y += sx(GAP);
    };
    auto sliderRow = [&](int id, const std::wstring& label, int vmin, int vmax, int val) {
        addLabel(0, ix, Y, iw - sx(80), sx(18), label);
        int vw = addLabel(id + VAL_OFFSET, ix + iw - sx(80), Y, sx(80), sx(18), valueText(id, val));
        widgets_[vw].right = true;
        widgets_[vw].text = std::to_wstring(val);
        Y += sx(22);
        addSlider(id, ix, Y, iw, vmin, vmax, val);
        Y += sx(28);
    };
    auto comboRow = [&](int id, const std::wstring& label, std::vector<std::wstring> items, int sel) {
        addLabel(0, ix, Y + sx(6), sx(150), sx(20), label);
        addCombo(id, ix + iw - sx(220), Y, sx(220), std::move(items), sel);
        Y += sx(40);
    };
    auto colorRow = [&](int id, const std::wstring& label, uint32_t color) {
        addLabel(0, ix, Y + sx(6), iw - sx(120), sx(20), label);
        addColor(id, ix + iw - sx(110), Y, sx(110), color, L"");
        Y += sx(40);
    };

    if (page_ == 0) {
        // ---- Hero (DonStars artwork) ----
        Card hero; hero.hero = true;
        hero.rc = { contentX_, Y, contentX_ + contentW_, Y + sx(248) };
        cards_.push_back(hero);
        heroRect_ = hero.rc;
        Y += sx(248) + sx(GAP);

        // ---- Overlay status ----
        int c1 = beginCard(L"Overlay", L"Master switch for the crosshair overlay.", ui::Icon::Power, false, true);
        addToggle(D_TOGGLE, ix, Y, iw, c.overlayEnabled,
                  c.overlayEnabled ? L"Disable overlay" : L"Enable overlay");
        Y += sx(36);
        endCard(c1);

        // ---- Current configuration ----
        int c2 = beginCard(L"Current Configuration", L"Live summary of your crosshair.", ui::Icon::Crosshair, false, true);
        {
            std::wstring sum1 = std::wstring(shapeName(c.shape)) + L"   •   Size " + std::to_wstring((int)c.size) +
                                L"   •   Opacity " + std::to_wstring((int)(c.opacity * 100)) + L"%";
            addLabel(0, ix, Y, iw, sx(20), sum1);
            Y += sx(26);
            std::wstring sum2 = c.centerPos ? L"Position: centered on monitor"
                                            : L"Position: " + std::to_wstring(c.posX) + L", " + std::to_wstring(c.posY);
            addLabel(0, ix, Y, iw, sx(20), sum2);
            Y += sx(30);
        }
        endCard(c2);

        // ---- Quick actions ----
        int c3 = beginCard(L"Quick Actions", L"Jump to a tool or reset your position.", ui::Icon::Sliders, false, true);
        {
            int bw = (iw - sx(20)) / 3;
            int by = Y;
            int b0 = addButton(D_QUICK_EDITOR, ix, by, bw, sx(36), L"Crosshair Editor");
            widgets_[b0].primary = true;
            addButton(D_QUICK_RESET, ix + bw + sx(10), by, bw, sx(36), L"Reset Position");
            addButton(NAV_POS, ix + 2 * (bw + sx(10)), by, bw, sx(36), L"Position");
            Y += sx(44);
        }
        endCard(c3);
    } else if (page_ == 1) {
        // ---- Live preview ----
        int cp = beginCard(L"Live Preview", L"Updates instantly as you edit.", ui::Icon::Crosshair, false, true);
        {
            int ph = sx(190);
            heroRect_ = { ix, Y, ix + iw, Y + ph }; // reuse heroRect_ slot as preview rect
            Y += ph + sx(4);
        }
        endCard(cp);

        // ---- Appearance ----
        int ca = beginCard(L"Appearance", L"Shape and style of the crosshair.", ui::Icon::Palette, true, expAppearance_);
        if (expAppearance_) {
            std::vector<std::wstring> shapes = { L"Cross", L"Dot", L"Circle", L"Square",
                L"Cross + Dot", L"Circle + Dot", L"PNG Image" };
            comboRow(C_SHAPE, L"Shape", shapes, (int)c.shape);
        }
        endCard(ca);

        // ---- Dimensions ----
        int cd = beginCard(L"Dimensions", L"Size, thickness and center gap.", ui::Icon::Ruler, true, expDimensions_);
        if (expDimensions_) {
            sliderRow(C_SIZE, L"Size", 4, 160, (int)c.size);
            sliderRow(C_THICK, L"Thickness", 1, 24, (int)c.thickness);
            sliderRow(C_GAP, L"Gap", 0, 120, (int)c.gap);
        }
        endCard(cd);

        // ---- Color & opacity ----
        int cc = beginCard(L"Color & Opacity", L"Color, transparency and outline.", ui::Icon::Palette, true, expColor_);
        if (expColor_) {
            colorRow(C_COLOR, L"Color", packColor(c.color.r, c.color.g, c.color.b));
            sliderRow(C_OPACITY, L"Opacity", 0, 100, (int)(c.opacity * 100));
            addToggle(C_OUTLINE, ix, Y, iw, c.outline, L"Outline");
            Y += sx(36);
            colorRow(C_OUTCOLOR, L"Outline color", packColor(c.outlineColor.r, c.outlineColor.g, c.outlineColor.b));
            sliderRow(C_OUTTHICK, L"Outline thickness", 1, 20, (int)c.outlineThickness);
        }
        endCard(cc);

        // ---- Saved crosshair gallery ----
        if (galleryDirty_) refreshGallery();
        int ci = beginCard(L"Crosshair Gallery",
                           L"Click a saved crosshair to use it. Add PNGs to the crosshairs folder to grow the gallery.",
                           ui::Icon::Image, false, true);
        {
            int tile = sx(76), gap = sx(10);
            int cols = std::max(1, (iw + gap) / (tile + gap));
            std::wstring cur = utf8ToWide(c.pngPath);
            for (auto& it : gallery_) it.selected = (c.shape == Shape::Png && it.path == cur);
            if (gallery_.empty()) {
                addLabel(0, ix, Y, iw, sx(20), L"No saved crosshairs yet. Click 'Add Crosshair' to import one.");
                Y += sx(26);
            } else {
                int rows = ((int)gallery_.size() + cols - 1) / cols;
                for (int i = 0; i < (int)gallery_.size(); ++i) {
                    int rr = i / cols, col = i % cols;
                    int tx = ix + col * (tile + gap);
                    int ty = Y + rr * (tile + gap);
                    gallery_[i].rc = { tx, ty, tx + tile, ty + tile };
                }
                Y += rows * (tile + gap) + sx(4);
            }
            int bw = (iw - sx(20)) / 3;
            int a0 = addButton(G_ADD, ix, Y, bw, sx(34), L"Add Crosshair");
            widgets_[a0].primary = true;
            addButton(C_PNG_CLEAR, ix + bw + sx(10), Y, bw, sx(34), L"Clear");
            addButton(G_OPENFOLDER, ix + 2 * (bw + sx(10)), Y, bw, sx(34), L"Open Folder");
            Y += sx(42);
            std::wstring st = std::to_wstring(gallery_.size()) + L" saved  •  " +
                              (app_->pngLoaded() ? L"current PNG loaded" : L"no PNG selected");
            addLabel(0, ix, Y, iw, sx(18), st);
            Y += sx(24);
        }
        endCard(ci);
    } else if (page_ == 2) {
        // ---- Monitor ----
        int cm = beginCard(L"Monitor", L"Select the display that hosts the crosshair.", ui::Icon::Position, false, true);
        {
            auto mons = enumerateMonitors();
            std::vector<std::wstring> monNames;
            for (size_t i = 0; i < mons.size(); ++i) {
                if (mons[i].primary) monNames.push_back(L"Primary (" + std::to_wstring((int)i + 1) + L")");
                else monNames.push_back(L"Monitor " + std::to_wstring((int)i + 1));
            }
            if (monNames.empty()) monNames.push_back(L"Primary");
            int sel = std::max(0, c.monitorIndex);
            if (sel >= (int)monNames.size()) sel = 0;
            comboRow(P_MONITOR, L"Display", monNames, sel);
            addToggle(P_CENTER, ix, Y, iw, c.centerPos, L"Center on monitor");
            Y += sx(36);
        }
        endCard(cm);

        // ---- Coordinates ----
        int cx = beginCard(L"Coordinates", L"Absolute position when not centered.", ui::Icon::Sliders, false, true);
        {
            addLabel(0, ix, Y, iw, sx(18), L"X position");
            Y += sx(20);
            if (!editX_) editX_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"0",
                WS_CHILD | ES_NUMBER | ES_AUTOHSCROLL, ix, Y, iw, sx(30), hwnd_, nullptr, nullptr, nullptr);
            SetWindowPos(editX_, HWND_TOP, ix, Y, iw, sx(30), SWP_NOACTIVATE);
            ShowWindow(editX_, SW_SHOW);
            Y += sx(34);
            addLabel(0, ix, Y, iw, sx(18), L"Y position");
            Y += sx(20);
            if (!editY_) editY_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"0",
                WS_CHILD | ES_NUMBER | ES_AUTOHSCROLL, ix, Y, iw, sx(30), hwnd_, nullptr, nullptr, nullptr);
            SetWindowPos(editY_, HWND_TOP, ix, Y, iw, sx(30), SWP_NOACTIVATE);
            ShowWindow(editY_, SW_SHOW);
            SetWindowTextW(editX_, std::to_wstring(c.posX).c_str());
            SetWindowTextW(editY_, std::to_wstring(c.posY).c_str());
            Y += sx(40);
            addButton(P_RESET, ix, Y, iw, sx(34), L"Reset to Center");
            Y += sx(42);
            addLabel(0, ix, Y, iw, sx(36),
                     L"X/Y are absolute screen coordinates. 'Center on monitor' overrides them.");
            Y += sx(40);
        }
        endCard(cx);
    } else {
        // ---- General ----
        int cg = beginCard(L"General", L"Startup behaviour.", ui::Icon::Settings, false, true);
        addToggle(S_STARTUP, ix, Y, iw, c.launchOnStartup, L"Launch on Windows startup");
        Y += sx(36);
        addToggle(S_MINIMIZED, ix, Y, iw, c.startMinimized, L"Start minimized to tray");
        Y += sx(36);
        endCard(cg);

        // ---- Hotkeys ----
        int ch2 = beginCard(L"Global Hotkeys", L"Click a key, then press a combination (Esc clears).", ui::Icon::Sliders, false, true);
        {
            struct HK { int id; int slot; const wchar_t* name; int combo; };
            HK hks[4] = {
                { S_HOT_OVL, 0, L"Toggle overlay", c.hotToggleOverlay },
                { S_HOT_CROSS, 1, L"Toggle crosshair", c.hotToggleCross },
                { S_HOT_RESET, 2, L"Reset position", c.hotResetPos },
                { S_HOT_PRESET, 3, L"Next preset", c.hotNextPreset },
            };
            for (int i = 0; i < 4; ++i) {
                addLabel(0, ix, Y + sx(4), iw - sx(180), sx(24), hks[i].name);
                std::wstring txt = hks[i].combo ? hotkeyText(hks[i].combo) : L"Set";
                addButton(hks[i].id, ix + iw - sx(170), Y, sx(170), sx(30), txt);
                Y += sx(36);
            }
        }
        endCard(ch2);

        // ---- Presets ----
        int cpr = beginCard(L"Presets", L"Save and recall crosshair configurations.", ui::Icon::Star, false, true);
        {
            std::vector<std::wstring> names;
            for (auto& p : c.presets) names.push_back(utf8ToWide(p.name));
            if (names.empty()) names.push_back(L"(no presets)");
            int psel = (c.activePreset >= 0 && c.activePreset < (int)names.size()) ? c.activePreset : 0;
            int comboW = std::max(sx(140), iw - sx(250));
            addCombo(S_PRESET_COMBO, ix, Y + sx(2), comboW, names, psel);
            addButton(S_PRESET_NEW, ix + iw - sx(240), Y, sx(72), sx(30), L"New");
            addButton(S_PRESET_RENAME, ix + iw - sx(160), Y, sx(90), sx(30), L"Rename");
            addButton(S_PRESET_DELETE, ix + iw - sx(70), Y, sx(70), sx(30), L"Delete");
            Y += sx(40);
            if (!editPreset_) editPreset_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | ES_AUTOHSCROLL, ix, Y, comboW, sx(30), hwnd_, nullptr, nullptr, nullptr);
            SetWindowPos(editPreset_, HWND_TOP, ix, Y, comboW, sx(30), SWP_NOACTIVATE);
            ShowWindow(editPreset_, SW_SHOW);
            Y += sx(40);
        }
        endCard(cpr);

        // ---- Application ----
        int cap = beginCard(L"Application", L"Reset, info, or exit DonScope.", ui::Icon::Info, false, true);
        {
            int bw = (iw - sx(20)) / 3;
            addButton(S_RESTORE, ix, Y, bw, sx(34), L"Restore Defaults");
            addButton(S_ABOUT, ix + bw + sx(10), Y, bw, sx(34), L"About");
            int ex = addButton(S_EXIT, ix + 2 * (bw + sx(10)), Y, bw, sx(34), L"Exit DonScope");
            widgets_[ex].danger = true;
            Y += sx(42);
        }
        endCard(cap);
    }

    // Clamp scroll.
    int total = Y + scrollY_;
    maxScroll_ = std::max(0, total - ch);
    if (scrollY_ > maxScroll_) { scrollY_ = maxScroll_; buildPage(); return; }
    if (scrollY_ < 0) scrollY_ = 0;

    // Repaint the content area and the always-on sidebar preview. The rest of
    // the sidebar is static while scrolling, so it is not invalidated here.
    if (hwnd_) {
        RECT inv{ sidebarW_, 0, cr.right, cr.bottom };
        InvalidateRect(hwnd_, &inv, FALSE);
        if (sidePreviewRect_.right > sidePreviewRect_.left && sidePreviewRect_.bottom > sidePreviewRect_.top)
            InvalidateRect(hwnd_, &sidePreviewRect_, FALSE);
    }

    // Hide edit controls that are not used on the current page (avoids the
    // hide-then-show flicker that happened on every rebuild).
    if (page_ != 2) { if (editX_) ShowWindow(editX_, SW_HIDE); if (editY_) ShowWindow(editY_, SW_HIDE); }
    if (page_ != 3) { if (editPreset_) ShowWindow(editPreset_, SW_HIDE); }

    building_ = false;
}

void SettingsWindow::refreshPresetCombo() {
    Config& c = app_->config();
    std::vector<std::wstring> names;
    for (auto& p : c.presets) names.push_back(utf8ToWide(p.name));
    if (names.empty()) names.push_back(L"(no presets)");
    int sel = (c.activePreset >= 0 && c.activePreset < (int)names.size()) ? c.activePreset : 0;
    int idx = findWidget(S_PRESET_COMBO);
    if (idx >= 0) { widgets_[idx].items = names; widgets_[idx].sel = sel; }
    else {
        int cw = contentW_ - sx(32) - sx(250);
        addCombo(S_PRESET_COMBO, contentX_ + sx(16), 0, std::max(sx(120), cw), names, sel);
        // reposition happens via SetWindowPos below in caller; mark for layout fix
    }
}

std::wstring SettingsWindow::hotkeyText(int combo) const {
    int vk = combo & 0xFF, mods = (combo >> 8) & 0xFF;
    std::wstring s;
    if (mods & MOD_CONTROL) s += L"Ctrl+";
    if (mods & MOD_ALT) s += L"Alt+";
    if (mods & MOD_SHIFT) s += L"Shift+";
    if (mods & MOD_WIN) s += L"Win+";
    wchar_t name[64] = L"";
    if (vk >= 'A' && vk <= 'Z') { name[0] = (wchar_t)vk; name[1] = 0; }
    else if (vk >= '0' && vk <= '9') { name[0] = (wchar_t)vk; name[1] = 0; }
    else if (vk >= VK_F1 && vk <= VK_F24) swprintf_s(name, L"F%d", vk - VK_F1 + 1);
    else switch (vk) {
        case VK_SPACE: wcscpy_s(name, L"Space"); break;
        case VK_RETURN: wcscpy_s(name, L"Enter"); break;
        case VK_TAB: wcscpy_s(name, L"Tab"); break;
        case VK_ESCAPE: wcscpy_s(name, L"Esc"); break;
        case VK_INSERT: wcscpy_s(name, L"Insert"); break;
        case VK_DELETE: wcscpy_s(name, L"Delete"); break;
        case VK_HOME: wcscpy_s(name, L"Home"); break;
        case VK_END: wcscpy_s(name, L"End"); break;
        case VK_PRIOR: wcscpy_s(name, L"PgUp"); break;
        case VK_NEXT: wcscpy_s(name, L"PgDn"); break;
        default: swprintf_s(name, L"0x%02X", vk); break;
    }
    return s + name;
}

// ===========================================================================
// Painting
// ===========================================================================
static bool isNavId(int id) { return id >= NAV_DASH && id <= NAV_SET; }

static ui::Icon navIcon(int id) {
    switch (id) {
        case NAV_DASH: return ui::Icon::Dashboard;
        case NAV_CROSS: return ui::Icon::Crosshair;
        case NAV_POS: return ui::Icon::Position;
        default: return ui::Icon::Settings;
    }
}

void SettingsWindow::paintNav(HDC dc, const ui::Widget& w) {
    RECT r = w.rc;
    bool active = w.pressed;
    if (active) {
        ui::fillRound(dc, r, 8, ui::rgb(ui::COL_SIDEBAR_HI));
        ui::fillRound(dc, { r.left, r.top + sx(9), r.left + sx(3), r.bottom - sx(9) }, 2, ui::rgb(ui::COL_ACCENT));
    } else if (w.hover) {
        ui::fillRound(dc, r, 8, ui::rgb(ui::COL_SIDEBAR_HI));
    }
    COLORREF ic = active ? ui::rgb(ui::COL_ACCENT_HI)
                          : (w.hover ? ui::rgb(ui::COL_TEXT) : ui::rgb(ui::COL_TEXT_DIM));
    int isz = sx(20);
    int ix = collapsed_ ? (r.left + (r.right - r.left - isz) / 2) : (r.left + sx(14));
    int iy = r.top + (r.bottom - r.top - isz) / 2;
    ui::drawIcon(dc, navIcon(w.id), ix, iy, isz, ic);
    if (!collapsed_) {
        HGDIOBJ of = SelectObject(dc, font_);
        SetTextColor(dc, active ? ui::rgb(ui::COL_TEXT) : ui::rgb(ui::COL_TEXT_DIM));
        SetBkMode(dc, TRANSPARENT);
        RECT tr{ r.left + sx(46), r.top, r.right - sx(8), r.bottom };
        DrawTextW(dc, w.text.c_str(), -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        SelectObject(dc, of);
    }
}

void SettingsWindow::paintCard(HDC dc, const Card& c) {
    if (c.hero) { paintHero(dc, c); return; }
    ui::fillRound(dc, c.rc, sx(CARD_RAD), ui::rgb(c.headerHover ? ui::COL_CARD_HI : ui::COL_CARD));
    ui::strokeRound(dc, c.rc, sx(CARD_RAD), ui::rgb(c.headerHover ? ui::COL_BORDER_HI : ui::COL_BORDER), 1);

    int headH = sx(c.desc.empty() ? 44 : 54);
    int isz = sx(22);
    int ix = c.rc.left + sx(16);
    int iy = c.rc.top + (headH - isz) / 2;
    ui::drawIcon(dc, c.icon, ix, iy, isz, ui::rgb(ui::COL_ACCENT));

    HGDIOBJ of = SelectObject(dc, fontBold_);
    SetTextColor(dc, ui::rgb(ui::COL_TEXT)); SetBkMode(dc, TRANSPARENT);
    RECT tr{ ix + isz + sx(12), c.rc.top + (c.desc.empty() ? 0 : sx(9)), c.rc.right - sx(40), c.rc.top + sx(26) };
    DrawTextW(dc, c.title.c_str(), -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    SelectObject(dc, of);

    if (!c.desc.empty()) {
        HGDIOBJ o2 = SelectObject(dc, fontSmall_);
        SetTextColor(dc, ui::rgb(ui::COL_TEXT_DIM)); SetBkMode(dc, TRANSPARENT);
        RECT dr{ ix + isz + sx(12), c.rc.top + sx(28), c.rc.right - sx(40), c.rc.top + headH };
        DrawTextW(dc, c.desc.c_str(), -1, &dr, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        SelectObject(dc, o2);
    }

    if (c.expandable) {
        int asz = sx(18);
        int ax = c.rc.right - sx(16) - asz;
        int ay = c.rc.top + (headH - asz) / 2;
        ui::drawIcon(dc, c.expanded ? ui::Icon::ChevronDown : ui::Icon::ChevronRight,
                     ax, ay, asz, ui::rgb(ui::COL_TEXT_DIM));
    }
}

void SettingsWindow::paintHero(HDC dc, const Card& c) {
    RECT r = c.rc;
    int w = r.right - r.left, h = r.bottom - r.top;
    ensureHeroDib(w, h);
    if (heroDib_) {
        HDC mem = CreateCompatibleDC(dc);
        HGDIOBJ ob = SelectObject(mem, heroDib_);
        BitBlt(dc, r.left, r.top, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob);
        DeleteDC(mem);
    } else {
        ui::fillRound(dc, r, sx(CARD_RAD), ui::rgb(ui::COL_CARD));
    }
    // Rounded border.
    ui::strokeRound(dc, r, sx(CARD_RAD), ui::rgb(ui::COL_BORDER), 1);

    // Branding text (left side, over the darker gradient area).
    int tx = r.left + sx(28);
    HGDIOBJ of = SelectObject(dc, fontTitle_);
    SetTextColor(dc, ui::rgb(ui::COL_WHITE)); SetBkMode(dc, TRANSPARENT);
    RECT tr{ tx, r.top + sx(40), r.left + w / 2, r.top + sx(74) };
    DrawTextW(dc, L"DonScope", -1, &tr, DT_SINGLELINE | DT_LEFT);
    SelectObject(dc, of);

    HGDIOBJ o2 = SelectObject(dc, font_);
    SetTextColor(dc, ui::rgb(0xD8D8E8)); SetBkMode(dc, TRANSPARENT);
    RECT sr{ tx, r.top + sx(78), r.left + w / 2, r.top + sx(100) };
    DrawTextW(dc, L"Precision crosshair overlay", -1, &sr, DT_SINGLELINE | DT_LEFT);
    SelectObject(dc, o2);

    // Status pill.
    Config& cfg = app_->config();
    bool on = cfg.overlayEnabled;
    std::wstring label = on ? L"Overlay active" : L"Overlay disabled";
    COLORREF pill = on ? ui::rgb(ui::COL_GOLD) : ui::rgb(ui::COL_TEXT_MUTE);
    HGDIOBJ o3 = SelectObject(dc, fontSmall_);
    SetTextColor(dc, ui::rgb(0x101018)); SetBkMode(dc, TRANSPARENT);
    RECT pr{ tx, r.bottom - sx(46), tx + sx(150), r.bottom - sx(22) };
    ui::fillRound(dc, pr, sx(12), pill);
    DrawTextW(dc, label.c_str(), -1, &pr, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    SelectObject(dc, o3);
}

void SettingsWindow::ensureHeroDib(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (heroDib_ && heroW_ == w && heroH_ == h) return;
    if (heroDib_) { DeleteObject(heroDib_); heroDib_ = nullptr; }
    heroW_ = w; heroH_ = h;
    heroStorage_.assign((size_t)w * h, 0xFF000000u);

    // Base near-black.
    for (auto& p : heroStorage_) p = 0xFF000000u | ui::COL_BG;

    // Cover-draw the artwork (aspect preserved, focal point upper-center).
    if (art_.valid && art_.w > 0 && art_.h > 0) {
        float scale = std::max((float)w / art_.w, (float)h / art_.h);
        float dw = art_.w * scale, dh = art_.h * scale;
        float focalX = 0.5f, focalY = 0.38f;
        float ox = (w - dw) * focalX;
        float oy = (h - dh) * focalY;
        for (int y = 0; y < h; ++y) {
            float v = ((y + 0.5f) - oy) / dh * art_.h - 0.5f;
            if (v < 0) v = 0; if (v > (float)(art_.h - 1)) v = (float)(art_.h - 1);
            int iy = (int)v; int iy1 = std::min(iy + 1, art_.h - 1); float fy = v - iy;
            for (int x = 0; x < w; ++x) {
                float u = ((x + 0.5f) - ox) / dw * art_.w - 0.5f;
                if (u < 0) u = 0; if (u > (float)(art_.w - 1)) u = (float)(art_.w - 1);
                int ix = (int)u; int ix1 = std::min(ix + 1, art_.w - 1); float fx = u - ix;
                auto S = [&](int sx_, int sy_) -> uint32_t { return art_.px[(size_t)sy_ * art_.w + sx_]; };
                uint32_t p00 = S(ix, iy), p10 = S(ix1, iy), p01 = S(ix, iy1), p11 = S(ix1, iy1);
                auto ch = [](uint32_t p, int sh) { return (p >> sh) & 0xFF; };
                float r = (ch(p00,16)*(1-fx)+ch(p10,16)*fx)*(1-fy) + (ch(p01,16)*(1-fx)+ch(p11,16)*fx)*fy;
                float g = (ch(p00,8)*(1-fx)+ch(p10,8)*fx)*(1-fy) + (ch(p01,8)*(1-fx)+ch(p11,8)*fx)*fy;
                float b = (ch(p00,0)*(1-fx)+ch(p10,0)*fx)*(1-fy) + (ch(p01,0)*(1-fx)+ch(p11,0)*fx)*fy;
                heroStorage_[(size_t)y * w + x] = 0xFF000000u | ((uint32_t)(b + 0.5f) << 16) |
                                                   ((uint32_t)(g + 0.5f) << 8) | (uint32_t)(r + 0.5f);
            }
        }
    }

    // Dark gradient scrim: stronger on the left (text) and toward the bottom.
    for (int y = 0; y < h; ++y) {
        float vv = (float)y / h;
        for (int x = 0; x < w; ++x) {
            float uu = (float)x / w;
            float aLeft = 0.62f * (1.0f - uu) + 0.10f;
            float aBot = 0.45f * vv;
            float a = std::min(0.86f, std::max(aLeft, aBot));
            uint32_t& p = heroStorage_[(size_t)y * w + x];
            uint8_t dr = (uint8_t)(p & 0xFF), dg = (uint8_t)((p >> 8) & 0xFF), db = (uint8_t)((p >> 16) & 0xFF);
            uint8_t nr = (uint8_t)(dr * (1 - a) + 0x0B * a);
            uint8_t ng = (uint8_t)(dg * (1 - a) + 0x0B * a);
            uint8_t nb = (uint8_t)(db * (1 - a) + 0x12 * a);
            p = 0xFF000000u | (nb << 16) | (ng << 8) | nr;
        }
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    HDC screen = GetDC(nullptr);
    void* bits = nullptr;
    heroDib_ = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (heroDib_ && bits) memcpy(bits, heroStorage_.data(), heroStorage_.size() * sizeof(uint32_t));
    ReleaseDC(nullptr, screen);
}

void SettingsWindow::paintPreview(HDC dc, int x, int y, int w, int h) {
    Canvas& canvas = previewCanvas_;
    canvas.reset(w, h);
    uint32_t bg = (0xFFu << 24) | (uint32_t)ui::COL_CARD2;
    uint32_t bg2 = (0xFFu << 24) | (uint32_t)ui::COL_CARD;
    for (int i = 0; i < w * h; ++i) canvas.px[i] = bg;
    for (int gx = 0; gx < w; gx += 24) for (int gy = 0; gy < h; ++gy) canvas.px[(size_t)gy * w + gx] = bg2;
    for (int gy = 0; gy < h; gy += 24) for (int gx = 0; gx < w; ++gx) canvas.px[(size_t)gy * w + gx] = bg2;

    OverlayParams p;
    Config& c = app_->config();
    p.shape = c.shape; p.color = c.color; p.size = c.size; p.thickness = c.thickness;
    p.gap = c.gap; p.opacity = c.opacity; p.outline = c.outline;
    p.outlineColor = c.outlineColor; p.outlineThickness = c.outlineThickness;
    p.png = app_->png();
    if (c.shape == Shape::Png) p.size = std::min(w, h) * 0.85f;
    renderCrosshairToCanvas(canvas, p, w * 0.5f, h * 0.5f);
    ui::blitCanvas(dc, canvas, x, y);

    ui::strokeRound(dc, { x, y, x + w, y + h }, sx(8), ui::rgb(ui::COL_BORDER), 1);
}

void SettingsWindow::paint(HDC dc) {
    RECT cr; GetClientRect(hwnd_, &cr);
    int cw = cr.right, ch = cr.bottom;

    ui::fillRect(dc, cr, ui::rgb(ui::COL_BG));
    ui::fillRect(dc, { 0, 0, sidebarW_, ch }, ui::rgb(ui::COL_SIDEBAR));

    // Sidebar (nav + collapse + version), not clipped.
    for (auto& w : widgets_) if (isNavId(w.id)) paintNav(dc, w);
    for (auto& w : widgets_) {
        if (w.id == BTN_COLLAPSE) {
            RECT r = w.rc;
            if (w.hover) ui::fillRound(dc, r, 7, ui::rgb(ui::COL_SIDEBAR_HI));
            ui::drawIcon(dc, collapsed_ ? ui::Icon::ChevronRight : ui::Icon::ChevronLeft,
                         r.left + sx(6), r.top + sx(6), sx(18), ui::rgb(ui::COL_TEXT_DIM));
        }
    }
    if (!collapsed_ && sidePreviewRect_.right > sidePreviewRect_.left && sidePreviewRect_.bottom > sidePreviewRect_.top)
        paintPreview(dc, sidePreviewRect_.left, sidePreviewRect_.top,
                     sidePreviewRect_.right - sidePreviewRect_.left,
                     sidePreviewRect_.bottom - sidePreviewRect_.top);

    // Content (clipped to the area right of the sidebar).
    int savedDc = SaveDC(dc);
    IntersectClipRect(dc, sidebarW_, 0, cw, ch);

    // Page header.
    {
        HGDIOBJ of = SelectObject(dc, fontTitle_);
        SetTextColor(dc, ui::rgb(ui::COL_TEXT)); SetBkMode(dc, TRANSPARENT);
        RECT tr{ contentX_, contentTop_ - sx(2), contentX_ + contentW_, contentTop_ + sx(30) };
        DrawTextW(dc, kPageTitle[page_], -1, &tr, DT_SINGLELINE | DT_LEFT);
        SelectObject(dc, of);
        HGDIOBJ o2 = SelectObject(dc, font_);
        SetTextColor(dc, ui::rgb(ui::COL_TEXT_DIM)); SetBkMode(dc, TRANSPARENT);
        RECT dr{ contentX_, contentTop_ + sx(30), contentX_ + contentW_, contentTop_ + sx(50) };
        DrawTextW(dc, kPageDesc[page_], -1, &dr, DT_SINGLELINE | DT_LEFT);
        SelectObject(dc, o2);
    }

    for (auto& c : cards_) paintCard(dc, c);

    // Gallery thumbnails (Crosshair page).
    if (page_ == 1) {
        for (int i = 0; i < (int)gallery_.size(); ++i) {
            const GalleryItem& it = gallery_[i];
            RECT r = it.rc;
            bool hov = (hoverGallery_ == i);
            ui::fillRound(dc, r, sx(8), ui::rgb(it.selected ? ui::COL_CARD_HI : ui::COL_CARD2));
            ui::strokeRound(dc, r, sx(8),
                            ui::rgb(it.selected ? ui::COL_ACCENT : (hov ? ui::COL_BORDER_HI : ui::COL_BORDER)),
                            it.selected ? 2 : 1);
            if (!it.thumb.empty())
                ui::blitCanvas(dc, it.thumb,
                               r.left + (r.right - r.left - it.thumb.w) / 2,
                               r.top + (r.bottom - r.top - it.thumb.h) / 2);
        }
    }

    // Preview (crosshair page uses heroRect_ slot).
    if (page_ == 1 && heroRect_.right > heroRect_.left)
        paintPreview(dc, heroRect_.left, heroRect_.top, heroRect_.right - heroRect_.left, heroRect_.bottom - heroRect_.top);

    for (auto& w : widgets_)
        if (!isNavId(w.id) && w.id != BTN_COLLAPSE) ui::paint(dc, w, font_, fontBold_);

    RestoreDC(dc, savedDc);

    // Dropdown (topmost, unclipped).
    if (openCombo_ >= 0 && openCombo_ < (int)widgets_.size()) {
        ui::Widget& c = widgets_[openCombo_];
        int ih = sx(28);
        RECT dr = c.rc; dr.top = c.rc.bottom + sx(2);
        dr.bottom = dr.top + ih * (int)c.items.size() + sx(8);
        if (dr.bottom > ch) { dr.bottom = c.rc.top - sx(2); dr.top = dr.bottom - (ih * (int)c.items.size() + sx(8)); }
        ui::fillRound(dc, dr, sx(8), ui::rgb(ui::COL_CARD2));
        ui::strokeRound(dc, dr, sx(8), ui::rgb(ui::COL_ACCENT), 1);
        for (int i = 0; i < (int)c.items.size(); ++i) {
            RECT ir{ dr.left + sx(4), dr.top + sx(4) + i * ih, dr.right - sx(4), dr.top + sx(4) + (i + 1) * ih };
            bool sel = (i == c.sel), hov = inRect(ir, mx_, my_);
            if (sel || hov) ui::fillRound(dc, ir, sx(5), ui::rgb(sel ? ui::COL_ACCENT : ui::COL_HOVER));
            HGDIOBJ o = SelectObject(dc, font_);
            SetTextColor(dc, ui::rgb(sel ? ui::COL_WHITE : ui::COL_TEXT)); SetBkMode(dc, TRANSPARENT);
            DrawTextW(dc, c.items[i].c_str(), -1, &ir, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            SelectObject(dc, o);
        }
    }

    if (captureSlot_ >= 0 && captureSlot_ < (int)widgets_.size()) {
        RECT b = widgets_[captureSlot_].rc;
        RECT t{ b.left, b.bottom + sx(2), b.right, b.bottom + sx(22) };
        ui::fillRound(dc, t, sx(5), ui::rgb(ui::COL_ACCENT));
        HGDIOBJ o = SelectObject(dc, fontSmall_);
        SetTextColor(dc, ui::rgb(ui::COL_WHITE)); SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, L"press keys... (Esc clears)", -1, &t, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        SelectObject(dc, o);
    }
}

void SettingsWindow::showAbout() {
    std::wstring msg = L"DonScope v1.0\n\n"
        L"A lightweight, native Windows custom crosshair overlay.\n\n"
        L"Built with C++20, Win32 API, and a hand-written\n"
        L"software rasterizer. No game-memory access or\n"
        L"process injection.\n\n"
        L"Configuration: %APPDATA%\\DonScope\\config.json";
    MessageBoxW(hwnd_, msg.c_str(), L"About DonScope", MB_OK | MB_ICONINFORMATION);
}

// ===========================================================================
// Input handling
// ===========================================================================
void SettingsWindow::onDown(int x, int y) {
    mx_ = x; my_ = y;

    if (openCombo_ >= 0) {
        ui::Widget& c = widgets_[openCombo_];
        int ih = sx(28);
        RECT dr = c.rc; dr.top = c.rc.bottom + sx(2);
        dr.bottom = dr.top + ih * (int)c.items.size() + sx(8);
        RECT cr; GetClientRect(hwnd_, &cr);
        if (dr.bottom > cr.bottom) { dr.bottom = c.rc.top - sx(2); dr.top = dr.bottom - (ih * (int)c.items.size() + sx(8)); }
        if (inRect(dr, x, y)) {
            int idx = (y - (dr.top + sx(4))) / ih;
            if (idx >= 0 && idx < (int)c.items.size()) { c.sel = idx; activateCombo(openCombo_); }
        }
        openCombo_ = -1;
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    for (int i = 0; i < (int)widgets_.size(); ++i) {
        ui::Widget& w = widgets_[i];
        if (w.id == BTN_COLLAPSE) { if (ui::hit(w, x, y)) { w.pressed = true; } continue; }
        if (!ui::hit(w, x, y)) continue;
        switch (w.type) {
            case ui::WType::Button:
                if (captureSlot_ == i) { captureSlot_ = -1; hotkeyCapturing_ = false; }
                else w.pressed = true;
                break;
            case ui::WType::Toggle: w.on = !w.on; handleWidgetAction(w.id); return;
            case ui::WType::Slider: dragSlider_ = i; w.dragging = true; updateSliderFromX(w, x); return;
            case ui::WType::Color: chooseColorFor(w.id); return;
            case ui::WType::Combo: openCombo_ = (openCombo_ == i) ? -1 : i; break;
            default: break;
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    // Gallery thumbnails (Crosshair page).
    if (page_ == 1) {
        for (int i = 0; i < (int)gallery_.size(); ++i)
            if (inRect(gallery_[i].rc, x, y)) { selectGallery(i); return; }
    }

    // Expandable card headers.
    for (auto& c : cards_) {
        if (!c.expandable) continue;
        int headH = sx(c.desc.empty() ? 44 : 54);
        RECT hr = c.rc; hr.bottom = hr.top + headH;
        if (inRect(hr, x, y)) {
            if (c.title == L"Appearance") expAppearance_ = !expAppearance_;
            else if (c.title == L"Dimensions") expDimensions_ = !expDimensions_;
            else if (c.title == L"Color & Opacity") expColor_ = !expColor_;
            buildPage();
            return;
        }
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::onUp(int x, int y) {
    if (dragSlider_ >= 0) {
        widgets_[dragSlider_].dragging = false;
        dragSlider_ = -1;
        app_->saveNow();
    }
    for (int i = 0; i < (int)widgets_.size(); ++i) {
        ui::Widget& w = widgets_[i];
        if (!w.pressed) continue;
        bool inside = ui::hit(w, x, y);
        w.pressed = false;
        if (!inside) { InvalidateRect(hwnd_, nullptr, FALSE); continue; }
        if (w.id == BTN_COLLAPSE) { collapsed_ = !collapsed_; buildPage(); return; }
        if (w.id == S_HOT_OVL) { captureSlot_ = i; captureHotSlot_ = 0; hotkeyCapturing_ = true; }
        else if (w.id == S_HOT_CROSS) { captureSlot_ = i; captureHotSlot_ = 1; hotkeyCapturing_ = true; }
        else if (w.id == S_HOT_RESET) { captureSlot_ = i; captureHotSlot_ = 2; hotkeyCapturing_ = true; }
        else if (w.id == S_HOT_PRESET) { captureSlot_ = i; captureHotSlot_ = 3; hotkeyCapturing_ = true; }
        else if (w.id == S_ABOUT) { showAbout(); }
        else handleWidgetAction(w.id);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::onMove(int x, int y) {
    mx_ = x; my_ = y;
    if (dragSlider_ >= 0) {
        updateSliderFromX(widgets_[dragSlider_], x);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    bool changed = false;
    for (auto& w : widgets_) {
        bool h = ui::hit(w, x, y) && w.type != ui::WType::Label;
        if (w.hover != h) { w.hover = h; changed = true; }
    }
    int hc = -1;
    for (int i = 0; i < (int)cards_.size(); ++i) {
        Card& c = cards_[i];
        if (!c.expandable) continue;
        int headH = sx(c.desc.empty() ? 44 : 54);
        RECT hr = c.rc; hr.bottom = hr.top + headH;
        if (inRect(hr, x, y)) { hc = i; break; }
    }
    for (auto& c : cards_) c.headerHover = false;
    if (hc >= 0) cards_[hc].headerHover = true;
    if (hc != hoverCard_) { hoverCard_ = hc; changed = true; }

    int hg = -1;
    if (page_ == 1)
        for (int i = 0; i < (int)gallery_.size(); ++i)
            if (inRect(gallery_[i].rc, x, y)) { hg = i; break; }
    if (hg != hoverGallery_) { hoverGallery_ = hg; changed = true; }

    if (changed) InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::onKey(WPARAM key) {
    if (captureSlot_ >= 0 && hotkeyCapturing_) {
        int vk = (int)key;
        Config& c = app_->config();
        int* slots[4] = { &c.hotToggleOverlay, &c.hotToggleCross, &c.hotResetPos, &c.hotNextPreset };
        if (vk == VK_ESCAPE) {
            *slots[captureHotSlot_] = 0;
            captureSlot_ = -1; captureHotSlot_ = -1; hotkeyCapturing_ = false;
            app_->onConfigChanged(); buildPage(); return;
        }
        if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN) return;
        int mods = 0;
        if (GetKeyState(VK_CONTROL) & 0x8000) mods |= MOD_CONTROL;
        if (GetKeyState(VK_MENU) & 0x8000) mods |= MOD_ALT;
        if (GetKeyState(VK_SHIFT) & 0x8000) mods |= MOD_SHIFT;
        if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) mods |= MOD_WIN;
        *slots[captureHotSlot_] = (mods << 8) | vk;
        captureSlot_ = -1; captureHotSlot_ = -1; hotkeyCapturing_ = false;
        app_->onConfigChanged(); buildPage(); return;
    }
    if (key == VK_ESCAPE && openCombo_ >= 0) { openCombo_ = -1; InvalidateRect(hwnd_, nullptr, FALSE); }
}

void SettingsWindow::updateSliderFromX(ui::Widget& w, int x) {
    int wpx = w.rc.right - w.rc.left;
    float t = wpx > 0 ? (float)(x - w.rc.left) / wpx : 0.f;
    t = std::max(0.f, std::min(1.f, t));
    w.value = w.vmin + (int)((w.vmax - w.vmin) * t + 0.5f);
    handleSlider(w.id, w.value);
    app_->applyOverlay();
}

void SettingsWindow::handleSlider(int id, int value) {
    Config& c = app_->config();
    switch (id) {
        case C_SIZE: c.size = (float)value; break;
        case C_THICK: c.thickness = (float)value; break;
        case C_GAP: c.gap = (float)value; break;
        case C_OPACITY: c.opacity = value / 100.f; break;
        case C_OUTTHICK: c.outlineThickness = (float)value; break;
    }
    int vi = findWidget(id + VAL_OFFSET);
    if (vi >= 0) widgets_[vi].text = valueText(id, value);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::activateCombo(int index) {
    ui::Widget& w = widgets_[index];
    Config& c = app_->config();
    switch (w.id) {
        case C_SHAPE: c.shape = (Shape)w.sel; break;
        case P_MONITOR: c.monitorIndex = w.sel; break;
        case S_PRESET_COMBO:
            if (w.sel >= 0 && w.sel < (int)c.presets.size()) {
                c.activePreset = w.sel;
                c.applyPreset(c.presets[w.sel]);
            }
            break;
    }
    app_->onConfigChanged();
    buildPage();
}

void SettingsWindow::chooseColorFor(int id) {
    if (!hwnd_ || !app_) return;
    Config& c = app_->config();
    COLORREF cur = (id == C_OUTCOLOR) ? RGB(c.outlineColor.r, c.outlineColor.g, c.outlineColor.b)
                                      : RGB(c.color.r, c.color.g, c.color.b);
    static COLORREF customColors[16] = {};
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd_;
    cc.lpCustColors = customColors;
    cc.rgbResult = cur;
    cc.Flags = CC_RGBINIT | CC_FULLOPEN;
    if (ChooseColorW(&cc)) {
        Color col{ (uint8_t)GetRValue(cc.rgbResult), (uint8_t)GetGValue(cc.rgbResult), (uint8_t)GetBValue(cc.rgbResult) };
        if (id == C_OUTCOLOR) c.outlineColor = col; else c.color = col;
        app_->onConfigChanged();
        buildPage();
    }
}

void SettingsWindow::importPng() {
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFile = file;
    ofn.nMaxFile = (DWORD)std::size(file);
    ofn.lpstrFilter = L"PNG Images\0*.png\0All Files\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        if (app_->loadPngFile(file)) {
            app_->config().shape = Shape::Png;
            app_->onConfigChanged();
            buildPage();
        } else {
            MessageBoxW(hwnd_, L"Could not load that image. Use a valid PNG file.",
                        L"DonScope", MB_OK | MB_ICONWARNING);
        }
    }
}

std::wstring SettingsWindow::crosshairsDir() {
    std::wstring dir = appDataDir() + L"\\crosshairs";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

void SettingsWindow::refreshGallery() {
    gallery_.clear();
    std::wstring dir = crosshairsDir();
    std::wstring pattern = dir + L"\\*.png";
    std::vector<std::wstring> removed;
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::wstring full = dir + L"\\" + fd.cFileName;
            RgbaImage img;
            if (!loadPng(full, img)) {
                // Unsupported/corrupt image: remove only this file.
                if (DeleteFileW(full.c_str())) removed.push_back(fd.cFileName);
                continue;
            }
            GalleryItem gi;
            gi.path = full;
            const int TS = 64;
            gi.thumb.reset(TS, TS);
            drawImage(gi.thumb, img, TS * 0.5f, TS * 0.5f, TS - 6, 1.0f);
            gallery_.push_back(std::move(gi));
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    galleryDirty_ = false;
    if (!removed.empty()) {
        std::wstring msg = L"These file(s) in your crosshairs folder were not valid images and were removed:\n\n";
        for (auto& n : removed) msg += n + L"\n";
        MessageBoxW(hwnd_, msg.c_str(), L"DonScope - Incompatible image", MB_OK | MB_ICONWARNING);
    }
}

void SettingsWindow::importCrosshair() {
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFile = file;
    ofn.nMaxFile = (DWORD)std::size(file);
    ofn.lpstrFilter = L"PNG Images\0*.png\0All Files\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;

    // Validate before copying: only supported PNG images are accepted.
    std::wstring src = file;
    size_t dotExt = src.find_last_of(L'.');
    bool isPng = (dotExt != std::wstring::npos) && lstrcmpiW(src.c_str() + dotExt, L".png") == 0;
    RgbaImage test;
    if (!isPng || !loadPng(src, test)) {
        MessageBoxW(hwnd_,
                    L"That file is not a supported image. Only valid PNG files can be used as crosshairs.",
                    L"DonScope - Incompatible image", MB_OK | MB_ICONWARNING);
        return;
    }

    std::wstring dir = crosshairsDir();
    size_t slash = src.find_last_of(L"\\/");
    std::wstring name = (slash == std::wstring::npos) ? src : src.substr(slash + 1);
    std::wstring dest = dir + L"\\" + name;
    if (GetFileAttributesW(dest.c_str()) != INVALID_FILE_ATTRIBUTES) {
        size_t dot = name.find_last_of(L'.');
        std::wstring stem = (dot == std::wstring::npos) ? name : name.substr(0, dot);
        std::wstring ext = (dot == std::wstring::npos) ? L"" : name.substr(dot);
        for (int k = 1; k < 1000; ++k) {
            dest = dir + L"\\" + stem + L"_" + std::to_wstring(k) + ext;
            if (GetFileAttributesW(dest.c_str()) == INVALID_FILE_ATTRIBUTES) break;
        }
    }
    if (!CopyFileW(src.c_str(), dest.c_str(), FALSE)) {
        MessageBoxW(hwnd_, L"Could not copy that file into the crosshairs folder.",
                    L"DonScope", MB_OK | MB_ICONWARNING);
        return;
    }
    galleryDirty_ = true;
    if (app_->loadPngFile(dest)) {
        app_->config().shape = Shape::Png;
        app_->onConfigChanged();
    }
    buildPage();
}

void SettingsWindow::openCrosshairsFolder() {
    std::wstring dir = crosshairsDir();
    ShellExecuteW(hwnd_, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void SettingsWindow::selectGallery(int index) {
    if (index < 0 || index >= (int)gallery_.size()) return;
    if (!app_->loadPngFile(gallery_[index].path)) {
        MessageBoxW(hwnd_, L"Could not load that crosshair image.",
                    L"DonScope", MB_OK | MB_ICONWARNING);
        return;
    }
    app_->config().shape = Shape::Png;
    app_->onConfigChanged();
    buildPage();
}

void SettingsWindow::applyNumberEdits() {
    Config& c = app_->config();
    if (editX_ && editY_) {
        wchar_t bx[32] = L"0", by[32] = L"0";
        GetWindowTextW(editX_, bx, 32);
        GetWindowTextW(editY_, by, 32);
        c.posX = _wtoi(bx);
        c.posY = _wtoi(by);
        c.centerPos = false;
    }
    app_->applyOverlay();
    app_->saveNow();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::handleWidgetAction(int id) {
    Config& c = app_->config();
    switch (id) {
        case NAV_DASH: page_ = 0; scrollY_ = 0; buildPage(); return;
        case NAV_CROSS: page_ = 1; scrollY_ = 0; buildPage(); return;
        case NAV_POS: page_ = 2; scrollY_ = 0; buildPage(); return;
        case NAV_SET: page_ = 3; scrollY_ = 0; buildPage(); return;

        case D_TOGGLE: c.overlayEnabled = widgetOn(D_TOGGLE); app_->onConfigChanged(); buildPage(); return;
        case D_QUICK_EDITOR: page_ = 1; scrollY_ = 0; buildPage(); return;
        case D_QUICK_RESET: app_->resetPosition(); buildPage(); return;

        case C_OUTLINE: c.outline = widgetOn(C_OUTLINE); app_->onConfigChanged(); buildPage(); return;
        case C_PNG_BROWSE: importPng(); return;
        case C_PNG_CLEAR: app_->clearPng(); buildPage(); return;
        case G_ADD: importCrosshair(); return;
        case G_OPENFOLDER: openCrosshairsFolder(); return;

        case P_CENTER: c.centerPos = widgetOn(P_CENTER); app_->onConfigChanged(); buildPage(); return;
        case P_RESET: app_->resetPosition(); buildPage(); return;

        case S_STARTUP: app_->setLaunchOnStartup(widgetOn(S_STARTUP)); return;
        case S_MINIMIZED: c.startMinimized = widgetOn(S_MINIMIZED); app_->saveNow(); return;

        case S_PRESET_NEW: {
            Preset p = c.snapshot("Preset " + std::to_string(c.presets.size() + 1));
            c.presets.push_back(p);
            c.activePreset = (int)c.presets.size() - 1;
            app_->saveNow(); buildPage(); return;
        }
        case S_PRESET_RENAME: {
            if (editPreset_ && c.activePreset >= 0 && c.activePreset < (int)c.presets.size()) {
                wchar_t nm[128] = L"";
                GetWindowTextW(editPreset_, nm, 128);
                if (nm[0]) c.presets[c.activePreset].name = wideToUtf8(nm);
                app_->saveNow(); buildPage();
            }
            return;
        }
        case S_PRESET_DELETE: {
            if (c.activePreset >= 0 && c.activePreset < (int)c.presets.size()) {
                c.presets.erase(c.presets.begin() + c.activePreset);
                c.activePreset = -1;
                app_->saveNow(); buildPage();
            }
            return;
        }
        case S_RESTORE:
            app_->config() = Config();
            app_->onConfigChanged();
            buildPage();
            MessageBoxW(hwnd_, L"Settings restored to defaults.", L"DonScope", MB_OK | MB_ICONINFORMATION);
            return;
        case S_EXIT: app_->exitApp(); return;
        default: break;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// ===========================================================================
// Window procedure
// ===========================================================================
LRESULT SettingsWindow::handle(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lp;
            mmi->ptMinTrackSize.x = sx(720);
            mmi->ptMinTrackSize.y = sx(520);
            return 0;
        }
        case WM_SIZE:
            buildPage();
            // Repaint the whole window on resize. buildPage() only invalidates
            // the content area and the *new* sidebar-preview rect, so growing
            // the window leaves the old preview position and the newly exposed
            // sidebar strip stale (the "cut/broken grid" that only cleared on a
            // click). A full invalidation is cheap and flicker-free here because
            // WM_PAINT renders to an offscreen buffer and blits once.
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        case WM_MOUSEWHEEL: {
            // Do nothing (and do not repaint) when there is nothing to scroll.
            if (maxScroll_ <= 0) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            int old = scrollY_;
            scrollY_ -= (delta / WHEEL_DELTA) * sx(64);
            if (scrollY_ < 0) scrollY_ = 0;
            if (scrollY_ > maxScroll_) scrollY_ = maxScroll_;
            if (scrollY_ == old) return 0; // already at an edge -> no repaint/flicker
            buildPage();
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd_, &ps);
            // Double-buffer: render to an offscreen bitmap, then blit once.
            // This removes the flicker/jank ("buggy animation") that occurred
            // when the page was rebuilt and painted directly to the screen DC.
            RECT cr; GetClientRect(hwnd_, &cr);
            int cw = cr.right, chh = cr.bottom;
            if (cw > 0 && chh > 0) {
                HDC mem = CreateCompatibleDC(dc);
                HBITMAP bmp = CreateCompatibleBitmap(dc, cw, chh);
                HGDIOBJ oldBmp = SelectObject(mem, bmp);
                paint(mem);
                BitBlt(dc, 0, 0, cw, chh, mem, 0, 0, SRCCOPY);
                SelectObject(mem, oldBmp);
                DeleteObject(bmp);
                DeleteDC(mem);
            }
            EndPaint(hwnd_, &ps);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONDOWN: onDown(GET_X(lp), GET_Y(lp)); return 0;
        case WM_LBUTTONUP: onUp(GET_X(lp), GET_Y(lp)); return 0;
        case WM_MOUSEMOVE: onMove(GET_X(lp), GET_Y(lp)); return 0;
        case WM_KEYDOWN: onKey(wp); return 0;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            HDC dc = (HDC)wp;
            SetTextColor(dc, ui::rgb(ui::COL_TEXT));
            SetBkColor(dc, ui::rgb(ui::COL_CARD2));
            return (LRESULT)bgBrush_;
        }
        case WM_COMMAND:
            // Ignore EN_CHANGE while the page is being (re)built so that setting
            // the edit text programmatically does not reset the crosshair position.
            if (HIWORD(wp) == EN_CHANGE && !building_) applyNumberEdits();
            return 0;
        case WM_CLOSE: app_->closeSettingsToTray(); return 0;
        case WM_DESTROY: return 0;
        case WM_DPICHANGED: {
            scale_ = HIWORD(wp) / 96.0f;
            if (scale_ < 0.75f) scale_ = 0.75f;
            if (scale_ > 3.0f) scale_ = 3.0f;
            createFonts();
            buildPage();
            return 0;
        }
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

LRESULT CALLBACK SettingsWindow::WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CREATE) {
        auto* self = (SettingsWindow*)((CREATESTRUCTW*)lp)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = h;
        return 0;
    }
    auto* self = (SettingsWindow*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (self) return self->handle(msg, wp, lp);
    return DefWindowProcW(h, msg, wp, lp);
}