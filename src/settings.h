#pragma once
#include <windows.h>
#include <vector>
#include <string>
#include "widgets.h"
#include "config.h"

class App;

class SettingsWindow {
public:
    explicit SettingsWindow(App* app) : app_(app) {}
    bool create();
    void destroy();
    void show();
    void hideToTray();
    bool isVisible() const { return visible_; }
    HWND hwnd() const { return hwnd_; }
    void refreshFromConfig();

private:
    struct Card {
        RECT rc{};
        std::wstring title;
        std::wstring desc;
        ui::Icon icon = ui::Icon::Dashboard;
        bool expandable = false;
        bool expanded = true;
        bool headerHover = false;
        bool hero = false; // dashboard artwork hero
    };

    struct GalleryItem {
        std::wstring path;
        Canvas thumb;      // small pre-rendered thumbnail (reused, not reloaded)
        RECT rc{};
        bool selected = false;
    };

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle(UINT, WPARAM, LPARAM);

    void createFonts();
    void buildPage();
    void clearDynamic();
    void paint(HDC dc);
    void paintNav(HDC dc, const ui::Widget& w);
    void paintCard(HDC dc, const Card& c);
    void paintHero(HDC dc, const Card& c);
    void paintPreview(HDC dc, int x, int y, int w, int h);
    void ensureHeroDib(int w, int h);
    void loadArtwork();
    void applyDarkCaption();
    void restorePlacement();
    void persistPlacement();

    int  addLabel(int id, int x, int y, int w, int h, const std::wstring& text);
    int  addButton(int id, int x, int y, int w, int h, const std::wstring& text);
    int  addToggle(int id, int x, int y, int w, bool on, const std::wstring& text);
    int  addSlider(int id, int x, int y, int w, int vmin, int vmax, int value);
    int  addColor(int id, int x, int y, int w, uint32_t color, const std::wstring& text);
    int  addCombo(int id, int x, int y, int w, std::vector<std::wstring> items, int sel);

    int  sx(int v) const { return (int)(v * scale_ + 0.5f); }
    int  findWidget(int id) const;
    bool widgetOn(int id) const;

    void onDown(int x, int y);
    void onUp(int x, int y);
    void onMove(int x, int y);
    void onKey(WPARAM key);
    void activateCombo(int index);
    void chooseColorFor(int id);
    void importPng();
    void refreshPresetCombo();
    void applyNumberEdits();
    void handleWidgetAction(int id);
    void handleSlider(int id, int value);
    void updateSliderFromX(ui::Widget& w, int x);
    std::wstring hotkeyText(int combo) const;
    void showAbout();

    // Saved-crosshair gallery (PNGs in %APPDATA%\DonScope\crosshairs).
    std::wstring crosshairsDir();
    void refreshGallery();
    void importCrosshair();
    void openCrosshairsFolder();
    void selectGallery(int index);

    App* app_ = nullptr;
    HWND hwnd_ = nullptr;
    std::vector<ui::Widget> widgets_;
    std::vector<Card> cards_;
    int page_ = 0;

    float scale_ = 1.0f;

    HFONT font_ = nullptr;
    HFONT fontBold_ = nullptr;
    HFONT fontTitle_ = nullptr;
    HFONT fontSmall_ = nullptr;
    HBRUSH bgBrush_ = nullptr;

    RgbaImage art_;
    HBITMAP heroDib_ = nullptr;
    int heroW_ = 0, heroH_ = 0;
    std::vector<uint32_t> heroStorage_;
    Canvas previewCanvas_; // reused across paints to avoid per-frame allocation

    std::vector<GalleryItem> gallery_;
    bool galleryDirty_ = true;
    int hoverGallery_ = -1;

    int sidebarW_ = 0, contentX_ = 0, contentW_ = 0;
    int scrollY_ = 0, maxScroll_ = 0, contentTop_ = 0;
    bool collapsed_ = false;
    bool expAppearance_ = true, expDimensions_ = true, expColor_ = true;

    int openCombo_ = -1;
    int dragSlider_ = -1;
    int captureSlot_ = -1;
    int captureHotSlot_ = -1;
    bool hotkeyCapturing_ = false;

    HWND editX_ = nullptr;
    HWND editY_ = nullptr;
    HWND editPreset_ = nullptr;

    RECT heroRect_{};
    RECT sidePreviewRect_{};
    int hoverCard_ = -1;
    int mx_ = 0, my_ = 0;

    bool visible_ = false;
    bool building_ = false; // true while buildPage runs (suppress edit EN_CHANGE)
};