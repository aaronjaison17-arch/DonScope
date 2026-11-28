#pragma once
#include <cstdint>
#include <vector>
#include "config.h"

// Straight-alpha RGBA image (0xAARRGGBB, alpha NOT premultiplied).
struct RgbaImage {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    bool valid = false;
};

// Premultiplied BGRA canvas (0xAARRGGBB with premultiplied RGB), used for
// UpdateLayeredWindow. Memory byte order is B,G,R,A as required by a 32bpp DIB.
struct Canvas {
    int w = 0, h = 0;
    uint32_t* px = nullptr;
    std::vector<uint32_t> storage;

    void reset(int width, int height) {
        w = width < 0 ? 0 : width;
        h = height < 0 ? 0 : height;
        storage.assign((size_t)w * (size_t)h, 0u);
        px = storage.data();
    }
    // Adopt external memory (e.g. DIB bits). Memory is cleared to transparent.
    void adopt(uint32_t* data, int width, int height) {
        px = data; w = width; h = height;
        if (px && w > 0 && h > 0) std::fill(px, px + (size_t)w * (size_t)h, 0u);
    }
    bool empty() const { return w <= 0 || h <= 0 || px == nullptr; }
};

void drawFilledCircle(Canvas& c, float cx, float cy, float radius, Color col, float alpha);
void drawRing(Canvas& c, float cx, float cy, float radius, float thickness, Color col, float alpha);
void drawLine(Canvas& c, float x0, float y0, float x1, float y1, float thickness, Color col, float alpha);
void drawRect(Canvas& c, float x0, float y0, float x1, float y1, Color col, float alpha);
void drawRectOutline(Canvas& c, float x0, float y0, float x1, float y1, float thickness, Color col, float alpha);
void drawImage(Canvas& c, const RgbaImage& img, float cx, float cy, float targetSize, float alpha);