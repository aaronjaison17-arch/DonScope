#include "widgets.h"
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace ui {

// ---------------------------------------------------------------------------
// GDI resource cache: avoids creating/destroying brushes and pens on every
// paint call. Keys are COLORREF values; the small palette means few entries.
// ---------------------------------------------------------------------------
struct GDICache {
    std::unordered_map<COLORREF, HBRUSH> brushes;
    std::unordered_map<uint64_t, HPEN> pens;

    HBRUSH brush(COLORREF c) {
        auto it = brushes.find(c);
        if (it != brushes.end()) return it->second;
        HBRUSH b = CreateSolidBrush(c);
        brushes.emplace(c, b);
        return b;
    }
    HPEN pen(COLORREF c, int th = 1) {
        uint64_t key = ((uint64_t)(uint32_t)c) | ((uint64_t)(unsigned)th << 32);
        auto it = pens.find(key);
        if (it != pens.end()) return it->second;
        HPEN p = CreatePen(PS_SOLID, th, c);
        pens.emplace(key, p);
        return p;
    }
    ~GDICache() {
        for (auto& kv : brushes) DeleteObject(kv.second);
        for (auto& kv : pens) DeleteObject(kv.second);
    }
};

static GDICache& gdi() {
    static GDICache cache;
    return cache;
}

void fillRect(HDC dc, RECT r, COLORREF col) {
    HBRUSH b = gdi().brush(col);
    HGDIOBJ ob = SelectObject(dc, b);
    PatBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, PATCOPY);
    SelectObject(dc, ob);
}

void fillRound(HDC dc, RECT r, int rad, COLORREF col) {
    if (rad < 0) rad = 0;
    HBRUSH b = gdi().brush(col);
    HPEN p = gdi().pen(col, 1);
    HGDIOBJ ob = SelectObject(dc, b);
    HGDIOBJ op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(dc, ob);
    SelectObject(dc, op);
}

void strokeRound(HDC dc, RECT r, int rad, COLORREF col, int th) {
    if (rad < 0) rad = 0;
    HPEN p = gdi().pen(col, th);
    HGDIOBJ op = SelectObject(dc, p);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(dc, ob);
    SelectObject(dc, op);
}

static void drawText(HDC dc, const std::wstring& s, RECT r, HFONT f, COLORREF col, UINT fmt) {
    HGDIOBJ of = SelectObject(dc, f);
    SetTextColor(dc, col);
    SetBkMode(dc, TRANSPARENT);
    RECT rr = r;
    DrawTextW(dc, s.c_str(), -1, &rr, fmt);
    SelectObject(dc, of);
}

// ---------------------------------------------------------------------------
// Monoline icon set. All icons are drawn inside a size x size box using a
// single pen whose width scales with the icon size for consistent stroke weight.
// Coordinates are expressed in a 24x24 design space and mapped to the box.
// ---------------------------------------------------------------------------
void drawIcon(HDC dc, Icon icon, int x, int y, int size, COLORREF color) {
    if (size <= 0) return;
    const float S = 24.0f;
    float k = size / S;
    auto P = [&](float dx, float dy) { return std::pair<int,int>(x + (int)(dx * k + 0.5f), y + (int)(dy * k + 0.5f)); };
    int th = std::max(1, (int)(1.7f * k + 0.5f));
    HPEN pen = gdi().pen(color, th);
    HGDIOBJ op = SelectObject(dc, pen);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    SetBkMode(dc, TRANSPARENT);

    auto line = [&](float x0, float y0, float x1, float y1) {
        auto a = P(x0, y0); auto b = P(x1, y1);
        MoveToEx(dc, a.first, a.second, nullptr);
        LineTo(dc, b.first, b.second);
    };
    auto circle = [&](float cx, float cy, float r) {
        auto c = P(cx, cy);
        int rr = (int)(r * k + 0.5f);
        if (rr < 1) rr = 1;
        Arc(dc, c.first - rr, c.second - rr, c.first + rr, c.second + rr, 0, 0, 0, 0);
    };

    switch (icon) {
        case Icon::Dashboard: {
            auto a = P(4, 4); auto b = P(20, 20);
            int x0 = a.first, y0 = a.second, x1 = b.first, y1 = b.second;
            int mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
            // four rounded-ish quadrants via rectangles
            Rectangle(dc, x0, y0, mx - 1, my - 1);
            Rectangle(dc, mx + 1, y0, x1, my - 1);
            Rectangle(dc, x0, my + 1, mx - 1, y1);
            Rectangle(dc, mx + 1, my + 1, x1, y1);
            break;
        }
        case Icon::Crosshair: {
            circle(12, 12, 7);
            line(12, 2, 12, 7);
            line(12, 17, 12, 22);
            line(2, 12, 7, 12);
            line(17, 12, 22, 12);
            break;
        }
        case Icon::Position: {
            // four-way move arrows
            line(12, 3, 12, 21); line(3, 12, 21, 12);
            line(12, 3, 9, 6);   line(12, 3, 15, 6);
            line(12, 21, 9, 18); line(12, 21, 15, 18);
            line(3, 12, 6, 9);   line(3, 12, 6, 15);
            line(21, 12, 18, 9); line(21, 12, 18, 15);
            break;
        }
        case Icon::Settings: {
            circle(12, 12, 3.2f);
            // gear teeth (8 short radial lines)
            for (int i = 0; i < 8; ++i) {
                float ang = i * 3.14159265f / 4.0f;
                float cx = 12 + std::cos(ang) * 8.5f;
                float cy = 12 + std::sin(ang) * 8.5f;
                float dx = 12 + std::cos(ang) * 6.0f;
                float dy = 12 + std::sin(ang) * 6.0f;
                line(cx, cy, dx, dy);
            }
            break;
        }
        case Icon::ChevronDown: line(6, 9, 12, 15); line(12, 15, 18, 9); break;
        case Icon::ChevronRight: line(9, 6, 15, 12); line(15, 12, 9, 18); break;
        case Icon::ChevronLeft: line(15, 6, 9, 12); line(9, 12, 15, 18); break;
        case Icon::Check: line(5, 12, 10, 17); line(10, 17, 19, 7); break;
        case Icon::Close: line(6, 6, 18, 18); line(18, 6, 6, 18); break;
        case Icon::Minimize: line(5, 12, 19, 12); break;
        case Icon::Image: {
            auto a = P(3, 4); auto b = P(21, 20);
            Rectangle(dc, a.first, a.second, b.first, b.second);
            circle(8, 9, 1.4f);
            line(4, 18, 10, 12); line(10, 12, 14, 16); line(14, 16, 18, 12); line(18, 12, 21, 16);
            break;
        }
        case Icon::Reset: {
            circle(12, 12, 7);
            line(12, 5, 12, 12); line(12, 12, 16, 14);
            break;
        }
        case Icon::Power: {
            circle(12, 12, 7);
            line(12, 3, 12, 11);
            break;
        }
        case Icon::Star: {
            // simple 5-point star polyline
            float pts[5][2];
            for (int i = 0; i < 5; ++i) {
                float ang = -1.5707963f + i * 3.14159265f * 2.0f / 5.0f;
                pts[i][0] = 12 + std::cos(ang) * 9.5f;
                pts[i][1] = 12 + std::sin(ang) * 9.5f;
            }
            for (int i = 0; i < 5; ++i) {
                float a0 = -1.5707963f + i * 3.14159265f * 2.0f / 5.0f;
                float a1 = a0 + 3.14159265f / 5.0f;
                float ix = 12 + std::cos(a1) * 4.0f;
                float iy = 12 + std::sin(a1) * 4.0f;
                line(pts[i][0], pts[i][1], ix, iy);
                float n0 = -1.5707963f + ((i + 1) % 5) * 3.14159265f * 2.0f / 5.0f;
                line(ix, iy, 12 + std::cos(n0) * 9.5f, 12 + std::sin(n0) * 9.5f);
            }
            break;
        }
        case Icon::Sliders: {
            line(4, 7, 20, 7); line(4, 12, 20, 12); line(4, 17, 20, 17);
            circle(9, 7, 2.0f); circle(15, 12, 2.0f); circle(8, 17, 2.0f);
            break;
        }
        case Icon::Palette: {
            circle(12, 12, 8);
            circle(8.5f, 9.5f, 1.2f); circle(14, 8, 1.2f); circle(16, 13, 1.2f);
            break;
        }
        case Icon::Ruler: {
            auto a = P(4, 15); auto b = P(20, 6);
            line(4, 15, 20, 6);
            line(8, 13.5f, 9.5f, 16); line(12, 12, 13.5f, 14.5f); line(16, 10.5f, 17.5f, 13);
            break;
        }
        case Icon::Info: {
            circle(12, 12, 8);
            line(12, 11, 12, 17);
            auto d = P(12, 7.5f);
            Rectangle(dc, d.first - 1, d.second - 1, d.first + 1, d.second + 1);
            break;
        }
    }

    SelectObject(dc, ob);
    SelectObject(dc, op);
}

void paint(HDC dc, const Widget& w, HFONT font, HFONT fontBold) {
    RECT r = w.rc;
    switch (w.type) {
        case WType::Label:
            drawText(dc, w.text, r, font, rgb(w.enabled ? COL_TEXT : COL_TEXT_DIM),
                     DT_SINGLELINE | DT_VCENTER | (w.right ? DT_RIGHT : DT_LEFT));
            break;

        case WType::Divider:
            {
                HPEN p = gdi().pen(rgb(COL_BORDER), 1);
                HGDIOBJ op = SelectObject(dc, p);
                MoveToEx(dc, r.left, r.top, nullptr);
                LineTo(dc, r.right, r.top);
                SelectObject(dc, op);
            }
            break;

        case WType::Button: {
            COLORREF bg, border, txt;
            if (w.danger) {
                bg = w.pressed ? rgb(0x7A2E2E) : w.hover ? rgb(0x5A2626) : rgb(0x3A1E1E);
                border = rgb(w.hover ? 0xC0564F : 0x6E3636);
                txt = rgb(w.hover || w.pressed ? COL_WHITE : 0xE6B8B4);
            } else if (w.primary) {
                bg = w.pressed ? rgb(COL_ACCENT_DK) : w.hover ? rgb(COL_ACCENT_HI) : rgb(COL_ACCENT);
                border = bg;
                txt = rgb(COL_WHITE);
            } else {
                bg = w.pressed ? rgb(COL_CARD2) : w.hover ? rgb(COL_CARD_HI) : rgb(COL_CARD2);
                border = rgb(w.hover ? COL_ACCENT : COL_BORDER);
                txt = rgb(w.hover || w.pressed ? COL_WHITE : COL_TEXT);
            }
            if (!w.enabled) { bg = rgb(COL_CARD); border = rgb(COL_BORDER); txt = rgb(COL_TEXT_MUTE); }
            fillRound(dc, r, 7, bg);
            strokeRound(dc, r, 7, border, 1);
            drawText(dc, w.text, r, fontBold, txt,
                     DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            break;
        }

        case WType::Toggle: {
            // On/Off button (left) with a clear text label (right). Reads as a
            // push button showing the current state rather than a slider switch.
            int h = r.bottom - r.top;
            int bw = (int)(h * 2.25f);
            if (bw < h * 2) bw = h * 2;
            RECT btn{ r.left, r.top, r.left + bw, r.bottom };
            COLORREF bg = w.on ? rgb(COL_ACCENT) : rgb(COL_CARD2);
            COLORREF border = w.on ? rgb(COL_ACCENT) : rgb(COL_BORDER_HI);
            fillRound(dc, btn, 7, bg);
            strokeRound(dc, btn, 7, border, 1);

            std::wstring state = w.on ? L"On" : L"Off";
            HGDIOBJ of = SelectObject(dc, fontBold);
            SetTextColor(dc, w.on ? rgb(COL_WHITE) : rgb(COL_TEXT_DIM));
            SetBkMode(dc, TRANSPARENT);
            RECT sr{ btn.left, btn.top, btn.right, btn.bottom };
            DrawTextW(dc, state.c_str(), -1, &sr, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            SelectObject(dc, of);

            if (r.right - btn.right > h / 3) {
                drawText(dc, w.text,
                         { btn.right + h / 2, r.top, r.right, r.bottom },
                         font, rgb(COL_TEXT), DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            }
            break;
        }

        case WType::Slider: {
            int trackY = r.top + (r.bottom - r.top) / 2;
            RECT tr{ r.left, trackY - 3, r.right, trackY + 3 };
            fillRound(dc, tr, 3, rgb(COL_TRACK));
            float t = (w.vmax > w.vmin) ? (float)(w.value - w.vmin) / (w.vmax - w.vmin) : 0.f;
            if (t < 0) t = 0; if (t > 1) t = 1;
            int fillX = r.left + (int)((r.right - r.left) * t);
            RECT fr{ r.left, trackY - 3, fillX, trackY + 3 };
            if (fillX > r.left) fillRound(dc, fr, 3, rgb(COL_ACCENT));
            int kr = w.dragging || w.hover ? 9 : 8;
            RECT knob{ fillX - kr, trackY - kr, fillX + kr, trackY + kr };
            fillRound(dc, knob, kr, rgb(COL_WHITE));
            if (w.dragging || w.hover) {
                RECT inner{ fillX - kr + 3, trackY - kr + 3, fillX + kr - 3, trackY + kr - 3 };
                fillRound(dc, inner, kr, rgb(COL_ACCENT_HI));
            }
            break;
        }

        case WType::Color: {
            RECT sw = r;
            RECT box{ sw.left, sw.top + 2, sw.left + 40, sw.bottom - 2 };
            fillRound(dc, box, 6, rgb(w.color));
            strokeRound(dc, box, 6, rgb(w.hover ? COL_ACCENT : COL_BORDER_HI), 1);
            drawText(dc, w.text, { box.right + 12, sw.top, sw.right, sw.bottom },
                     font, rgb(COL_TEXT), DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            break;
        }

        case WType::Combo: {
            COLORREF bg = w.hover || w.open ? rgb(COL_CARD_HI) : rgb(COL_CARD2);
            fillRound(dc, r, 7, bg);
            strokeRound(dc, r, 7, rgb(w.open ? COL_ACCENT : (w.hover ? COL_BORDER_HI : COL_BORDER)), 1);
            std::wstring label = w.items.empty() ? L"" : w.items[w.sel];
            drawText(dc, label, { r.left + 12, r.top, r.right - 28, r.bottom },
                     font, rgb(COL_TEXT), DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            int ax = r.right - 18, ay = r.top + (r.bottom - r.top) / 2;
            HPEN p = gdi().pen(rgb(COL_TEXT_DIM), 2);
            HGDIOBJ op = SelectObject(dc, p);
            if (w.open) {
                MoveToEx(dc, ax - 4, ay + 2, nullptr); LineTo(dc, ax, ay - 2); LineTo(dc, ax + 4, ay + 2);
            } else {
                MoveToEx(dc, ax - 4, ay - 2, nullptr); LineTo(dc, ax, ay + 2); LineTo(dc, ax + 4, ay - 2);
            }
            SelectObject(dc, op);
            break;
        }
    }
}

void blitCanvas(HDC dc, const Canvas& c, int x, int y) {
    if (c.empty()) return;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = c.w;
    bmi.bmiHeader.biHeight = -c.h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, x, y, c.w, c.h, 0, 0, 0, c.h, c.px, &bmi, DIB_RGB_COLORS);
}

} // namespace ui