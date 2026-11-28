#pragma once
#include <string>
#include <vector>
#include <cstdint>

enum class Shape { Cross = 0, Dot, Circle, Square, CrossDot, CircleDot, Png };

struct Color {
    uint8_t r = 255, g = 255, b = 255;
};

struct Preset {
    std::string name;
    Shape shape = Shape::CrossDot;
    Color color{0, 255, 255};
    float size = 22.f;
    float thickness = 2.f;
    float gap = 5.f;
    float opacity = 1.f;
    bool outline = false;
    Color outlineColor{0, 0, 0};
    float outlineThickness = 1.5f;
    bool centerPos = true;
    int monitorIndex = 0;
    int posX = 0, posY = 0;
    std::string pngPath;
};

struct Config {
    // crosshair
    Shape shape = Shape::CrossDot;
    Color color{0, 255, 255};
    float size = 22.f;
    float thickness = 2.f;
    float gap = 5.f;
    float opacity = 1.f;
    bool outline = false;
    Color outlineColor{0, 0, 0};
    float outlineThickness = 1.5f;
    std::string pngPath;

    // position
    bool centerPos = true;
    int monitorIndex = 0; // 0 = primary, 1..N = enumerated
    int posX = 0, posY = 0; // absolute virtual-screen coords for custom mode

    // app
    bool overlayEnabled = true;
    bool launchOnStartup = false;
    bool startMinimized = false;

    // window placement (persisted so the main window restores its geometry)
    bool winPlaced = false;
    bool winMaximized = false;
    int winX = 0, winY = 0, winW = 0, winH = 0;

    // hotkeys: low byte = VK, high byte = MOD_* flags; 0 = unset
    int hotToggleOverlay = 0;
    int hotToggleCross = 0;
    int hotResetPos = 0;
    int hotNextPreset = 0;

    // presets
    std::vector<Preset> presets;
    int activePreset = -1;

    Preset snapshot(const std::string& name) const;
    void applyPreset(const Preset& p);
};

std::wstring appDataDir();      // %APPDATA%\DonScope (created)
std::wstring configFilePath();  // full path to config.json

Config loadConfig(const std::wstring& path, bool& ok);
bool saveConfig(const Config& cfg, const std::wstring& path);

const wchar_t* shapeName(Shape s);