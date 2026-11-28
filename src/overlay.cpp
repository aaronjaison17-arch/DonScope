#include "overlay.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include "util.h"

static const wchar_t* kOverlayClass = L"DonScopeOverlay";

void renderCrosshairToCanvas(Canvas& c, const OverlayParams& p, float cx, float cy) {
    const float half = p.size * 0.5f;
    const float gap = p.gap;
    auto outline = [&](auto drawFn) {
        if (p.outline && p.outlineThickness > 0.f) drawFn(p.outlineColor, p.outlineThickness, true);
    };

    switch (p.shape) {
        case Shape::Cross: {
            auto arms = [&](Color col, float th, bool) {
                drawLine(c, cx - half, cy, cx - gap, cy, th, col, p.opacity);
                drawLine(c, cx + gap, cy, cx + half, cy, th, col, p.opacity);
                drawLine(c, cx, cy - half, cx, cy - gap, th, col, p.opacity);
                drawLine(c, cx, cy + gap, cx, cy + half, th, col, p.opacity);
            };
            outline(arms);
            arms(p.color, p.thickness, false);
            break;
        }
        case Shape::Dot: {
            float r = std::max(p.size * 0.12f, p.thickness * 0.6f);
            if (p.outline) drawFilledCircle(c, cx, cy, r + p.outlineThickness, p.outlineColor, p.opacity);
            drawFilledCircle(c, cx, cy, r, p.color, p.opacity);
            break;
        }
        case Shape::Circle: {
            float radius = std::max(1.f, half - p.thickness * 0.5f);
            if (p.outline) drawRing(c, cx, cy, radius, p.thickness + 2 * p.outlineThickness, p.outlineColor, p.opacity);
            drawRing(c, cx, cy, radius, p.thickness, p.color, p.opacity);
            break;
        }
        case Shape::Square: {
            float x0 = cx - half, y0 = cy - half, x1 = cx + half, y1 = cy + half;
            if (p.outline) drawRectOutline(c, x0, y0, x1, y1, p.thickness + 2 * p.outlineThickness, p.outlineColor, p.opacity);
            drawRectOutline(c, x0, y0, x1, y1, p.thickness, p.color, p.opacity);
            break;
        }
        case Shape::CrossDot: {
            auto arms = [&](Color col, float th, bool) {
                drawLine(c, cx - half, cy, cx - gap, cy, th, col, p.opacity);
                drawLine(c, cx + gap, cy, cx + half, cy, th, col, p.opacity);
                drawLine(c, cx, cy - half, cx, cy - gap, th, col, p.opacity);
                drawLine(c, cx, cy + gap, cx, cy + half, th, col, p.opacity);
            };
            outline(arms);
            arms(p.color, p.thickness, false);
            float r = std::max(p.size * 0.12f, p.thickness * 0.6f);
            if (p.outline) drawFilledCircle(c, cx, cy, r + p.outlineThickness, p.outlineColor, p.opacity);
            drawFilledCircle(c, cx, cy, r, p.color, p.opacity);
            break;
        }
        case Shape::CircleDot: {
            float radius = std::max(1.f, half - p.thickness * 0.5f);
            if (p.outline) drawRing(c, cx, cy, radius, p.thickness + 2 * p.outlineThickness, p.outlineColor, p.opacity);
            drawRing(c, cx, cy, radius, p.thickness, p.color, p.opacity);
            float r = std::max(p.size * 0.12f, p.thickness * 0.6f);
            if (p.outline) drawFilledCircle(c, cx, cy, r + p.outlineThickness, p.outlineColor, p.opacity);
            drawFilledCircle(c, cx, cy, r, p.color, p.opacity);
            break;
        }
        case Shape::Png: {
            if (p.png && p.png->valid) drawImage(c, *p.png, cx, cy, p.size, p.opacity);
            break;
        }
    }
}

void Overlay::computeBounds(int& winLeft, int& winTop, int& winW, int& winH,
                            float& cx, float& cy) {
    auto mons = enumerateMonitors();
    const MonitorInfo* chosen = nullptr;
    if (mons.empty()) {
        winLeft = winTop = 0;
        winW = GetSystemMetrics(SM_CXSCREEN);
        winH = GetSystemMetrics(SM_CYSCREEN);
        cx = winW * 0.5f;
        cy = winH * 0.5f;
        return;
    }

    if (params_.monitorIndex <= 0 || params_.monitorIndex > (int)mons.size()) {
        for (auto& m : mons) if (m.primary) { chosen = &m; break; }
        if (!chosen) chosen = &mons[0];
    } else {
        chosen = &mons[params_.monitorIndex - 1];
    }

    const int ml = chosen->rc.left;
    const int mt = chosen->rc.top;
    const int mw = chosen->rc.right - chosen->rc.left;
    const int mh = chosen->rc.bottom - chosen->rc.top;

    if (params_.centerPos) {
        cx = mw * 0.5f;
        cy = mh * 0.5f;
    } else {
        cx = (float)(params_.posX - ml);
        cy = (float)(params_.posY - mt);
    }

    // Window bounds sized to the crosshair extent plus a margin for outline,
    // anti-aliasing bleed, and a small pad. Clamped to the monitor so the
    // overlay never spans displays.
    const float half = params_.size * 0.5f;
    const float margin = half + params_.outlineThickness + 2.f;
    float l = cx - margin, t = cy - margin;
    float r = cx + margin, b = cy + margin;

    // Clamp window to monitor so the overlay never spans displays.
    // Two-pass: expand to fit on one side, then clamp the other, with a
    // final safety clamp so size larger than the monitor can't oscillate.
    float mlf = (float)ml, mtf = (float)mt;
    float mrf = (float)(ml + mw), mbf = (float)(mt + mh);
    if (l < mlf) { r += mlf - l; l = mlf; }
    if (r > mrf) { l -= r - mrf; r = mrf; }
    if (l < mlf) l = mlf;
    if (t < mtf) { b += mtf - t; t = mtf; }
    if (b > mbf) { t -= b - mbf; b = mbf; }
    if (t < mtf) t = mtf;

    winLeft = (int)std::floor(l);
    winTop = (int)std::floor(t);
    winW = std::max(1, (int)std::ceil(r) - winLeft);
    winH = std::max(1, (int)std::ceil(b) - winTop);

    // cx/cy relative to the window origin (where the crosshair is drawn in the DIB).
    cx -= winLeft;
    cy -= winTop;
}

bool Overlay::create() {
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kOverlayClass;
    wc.hCursor = nullptr;
    wc.hbrBackground = nullptr;
    RegisterClassExW(&wc);

    DWORD ex = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT |
               WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    hwnd_ = CreateWindowExW(ex, kOverlayClass, L"", WS_POPUP, 0, 0, 0, 0,
                             nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd_) return false;

    memDc_ = CreateCompatibleDC(nullptr);
    if (!memDc_) return false;

    // Keep a 1x1 placeholder bitmap selected so the real DIB can always be
    // deselected before being deleted (avoids a GDI leak on resize).
    placeholderBmp_ = CreateBitmap(1, 1, 1, 1, nullptr);
    if (placeholderBmp_) SelectObject(memDc_, placeholderBmp_);

    return true;
}

void Overlay::destroy() {
    if (dib_) {
        SelectObject(memDc_, placeholderBmp_);
        DeleteObject(dib_);
        dib_ = nullptr;
        dibBits_ = nullptr;
    }
    if (placeholderBmp_) { DeleteObject(placeholderBmp_); placeholderBmp_ = nullptr; }
    if (memDc_) { DeleteDC(memDc_); memDc_ = nullptr; }
    dibW_ = dibH_ = 0;
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
}

void Overlay::setVisible(bool v) {
    visible_ = v;
    if (!hwnd_) return;
    if (v) {
        redraw();
        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    } else {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

void Overlay::update(const OverlayParams& p) {
    params_ = p;
    if (!hwnd_) return;

    int wl, wt, ww, wh;
    float cx, cy;
    computeBounds(wl, wt, ww, wh, cx, cy);

    // Only move/resize when geometry actually changes.
    if (winLeft_ != wl || winTop_ != wt) {
        winLeft_ = wl;
        winTop_ = wt;
        SetWindowPos(hwnd_, HWND_TOPMOST, wl, wt, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
    if (dibW_ != ww || dibH_ != wh) {
        SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, ww, wh,
                     SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }

    if (visible_) redraw();
}

void Overlay::refresh() {
    if (hwnd_ && visible_) redraw();
}

void Overlay::redraw() {
    if (!hwnd_ || !memDc_) return;

    int wl, wt, ww, wh;
    float cx, cy;
    computeBounds(wl, wt, ww, wh, cx, cy);

    if (ww <= 0 || wh <= 0) return;

    if (ww != dibW_ || wh != dibH_ || !dib_) {
        // Deselect the current DIB before deleting it to avoid a GDI leak.
        if (dib_) SelectObject(memDc_, placeholderBmp_);
        if (dib_) { DeleteObject(dib_); dib_ = nullptr; dibBits_ = nullptr; }

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = ww;
        bmi.bmiHeader.biHeight = -wh; // top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        dib_ = CreateDIBSection(memDc_, &bmi, DIB_RGB_COLORS, &dibBits_, nullptr, 0);
        if (!dib_) return;
        SelectObject(memDc_, dib_);
        dibW_ = ww; dibH_ = wh;
    }

    Canvas canvas;
    canvas.adopt((uint32_t*)dibBits_, ww, wh);

    renderCrosshairToCanvas(canvas, params_, cx, cy);

    POINT dst{ wl, wt };
    SIZE size{ ww, wh };
    POINT src{ 0, 0 };
    // AC_SRC_ALPHA is essential: it makes UpdateLayeredWindow honor the
    // per-pixel alpha in the DIB. With AlphaFormat == 0 the whole surface is
    // forced opaque (SourceConstantAlpha = 255), which produces a black box
    // around the crosshair.
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(hwnd_, nullptr, &dst, &size, memDc_, &src, 0, &bf, ULW_ALPHA);
}

LRESULT CALLBACK Overlay::WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_DESTROY: return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
