#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>
#include "raster.h"

namespace ui {

// ---------------------------------------------------------------------------
// DonStars / Wintoys-inspired theme (0xRRGGBB).
// Near-black surfaces, deep charcoal sidebar, slightly lighter cards, restrained
// purple accent, white primary text, muted gray secondary text, subtle borders.
// ---------------------------------------------------------------------------
constexpr uint32_t COL_BG        = 0x0E0E13; // near-black application background
constexpr uint32_t COL_SIDEBAR   = 0x09090D; // deep charcoal sidebar surface
constexpr uint32_t COL_SIDEBAR_HI= 0x15151C; // sidebar hover / active surface
constexpr uint32_t COL_CARD      = 0x16161E; // card surface
constexpr uint32_t COL_CARD_HI   = 0x1D1D27; // card hover / selected surface
constexpr uint32_t COL_CARD2     = 0x202029; // nested surface (inputs)
constexpr uint32_t COL_ACCENT    = 0x8B5CF6; // DonStars purple
constexpr uint32_t COL_ACCENT_HI = 0xA78BFA; // bright purple (hover/active)
constexpr uint32_t COL_ACCENT_DK = 0x6D3FE0; // deep purple (pressed)
constexpr uint32_t COL_TEXT      = 0xF2F2F7; // primary text
constexpr uint32_t COL_TEXT_DIM  = 0x9698AC; // secondary text
constexpr uint32_t COL_TEXT_MUTE = 0x6A6C80; // tertiary text
constexpr uint32_t COL_BORDER    = 0x272733; // subtle border
constexpr uint32_t COL_BORDER_HI = 0x343442; // stronger border
constexpr uint32_t COL_HOVER     = 0x20202B; // generic hover fill
constexpr uint32_t COL_TRACK     = 0x2A2A37; // slider / toggle track
constexpr uint32_t COL_GOLD      = 0xC9A24B; // restrained gold accent
constexpr uint32_t COL_BROWN     = 0x6B4A2E; // restrained brown accent
constexpr uint32_t COL_WHITE     = 0xFFFFFF;
constexpr uint32_t COL_BLACK     = 0x000000;

inline COLORREF rgb(uint32_t c) { return RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }

// A small, consistent monoline icon set (drawn with GDI, ~1.6px stroke).
enum class Icon {
    Dashboard = 0, Crosshair, Position, Settings,
    ChevronDown, ChevronRight, ChevronLeft, Check, Close, Minimize,
    Image, Reset, Power, Star, Sliders, Palette, Ruler, Info
};

enum class WType { Label, Button, Toggle, Slider, Color, Combo, Divider };

struct Widget {
    WType type = WType::Label;
    RECT rc{};
    int id = 0;
    std::wstring text;
    bool on = false;
    bool hover = false;
    bool pressed = false;
    int vmin = 0, vmax = 100, value = 0;
    bool dragging = false;
    uint32_t color = 0xFFFFFF;
    std::vector<std::wstring> items;
    int sel = 0;
    bool open = false;
    bool enabled = true;
    bool primary = false;   // accent-filled button
    bool danger = false;    // red-tinted button (exit)
    bool right = false;     // right-align label text
};

inline void setRect(Widget& w, int x, int y, int ww, int hh) { w.rc = { x, y, x + ww, y + hh }; }
inline bool hit(const Widget& w, int x, int y) {
    return x >= w.rc.left && x < w.rc.right && y >= w.rc.top && y < w.rc.bottom;
}

void paint(HDC dc, const Widget& w, HFONT font, HFONT fontBold);

// Paint a premultiplied canvas into a rect at (x,y) with alpha.
void blitCanvas(HDC dc, const Canvas& c, int x, int y);

// Draw a monoline icon of the given size (square) with its top-left at (x,y).
void drawIcon(HDC dc, Icon icon, int x, int y, int size, COLORREF color);

// Rounded-rectangle helpers shared with the settings window.
void fillRound(HDC dc, RECT r, int rad, COLORREF col);
void strokeRound(HDC dc, RECT r, int rad, COLORREF col, int th);
void fillRect(HDC dc, RECT r, COLORREF col);

} // namespace ui