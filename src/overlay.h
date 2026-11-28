#pragma once
#include "raster.h"
#include "config.h"
#include <windows.h>

struct OverlayParams {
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
    const RgbaImage* png = nullptr; // may be null
};

// Shared software renderer for the crosshair (used by overlay and preview).
void renderCrosshairToCanvas(Canvas& c, const OverlayParams& p, float cx, float cy);

class Overlay {
public:
    bool create();
    void destroy();
    void setVisible(bool v);
    bool visible() const { return visible_; }
    // Recompute target monitor, window geometry and redraw from params.
    void update(const OverlayParams& p);
    // Recompute geometry from current params (e.g. after display change).
    void refresh();
    HWND hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    void computeBounds(int& winLeft, int& winTop, int& winW, int& winH,
                       float& cx, float& cy);
    void redraw();

    HWND hwnd_ = nullptr;
    HDC memDc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HBITMAP placeholderBmp_ = nullptr; // 1x1 placeholder kept selected so the real DIB can be deselected before deletion
    void* dibBits_ = nullptr;
    int dibW_ = 0, dibH_ = 0;
    OverlayParams params_;
    bool visible_ = true;
    int winLeft_ = 0, winTop_ = 0;
};
