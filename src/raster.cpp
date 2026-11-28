#include "raster.h"
#include <cmath>
#include <algorithm>

static inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

static inline void blend(Canvas& c, int x, int y, Color col, float alpha, float cov) {
    if (cov <= 0.f || alpha <= 0.f) return;
    if (x < 0 || y < 0 || x >= c.w || y >= c.h) return;
    float a = alpha * cov;
    if (a <= 0.f) return;
    uint32_t sa = (uint32_t)(a * 255.f + 0.5f);
    if (sa <= 0) return;
    if (sa > 255) sa = 255;
    uint32_t sr = ((uint32_t)col.r * sa + 127) / 255;
    uint32_t sg = ((uint32_t)col.g * sa + 127) / 255;
    uint32_t sb = ((uint32_t)col.b * sa + 127) / 255;

    uint32_t d = c.px[(size_t)y * c.w + x];
    uint32_t da = (d >> 24) & 0xFF;
    uint32_t dr = (d >> 16) & 0xFF;
    uint32_t dg = (d >> 8) & 0xFF;
    uint32_t db = d & 0xFF;

    uint32_t inv = 255 - sa;
    uint32_t oa = sa + (da * inv + 127) / 255;
    uint32_t orr = sr + (dr * inv + 127) / 255;
    uint32_t og = sg + (dg * inv + 127) / 255;
    uint32_t ob = sb + (db * inv + 127) / 255;
    if (oa > 255) oa = 255;
    c.px[(size_t)y * c.w + x] = (oa << 24) | (orr << 16) | (og << 8) | ob;
}

void drawFilledCircle(Canvas& c, float cx, float cy, float radius, Color col, float alpha) {
    if (radius <= 0.f) return;
    int x0 = (int)std::floor(cx - radius - 1.f);
    int x1 = (int)std::ceil(cx + radius + 1.f);
    int y0 = (int)std::floor(cy - radius - 1.f);
    int y1 = (int)std::ceil(cy + radius + 1.f);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f) - cx;
            float dy = (y + 0.5f) - cy;
            float dist = std::sqrt(dx * dx + dy * dy);
            float cov = clamp01(radius + 0.5f - dist);
            blend(c, x, y, col, alpha, cov);
        }
    }
}

void drawRing(Canvas& c, float cx, float cy, float radius, float thickness, Color col, float alpha) {
    float half = thickness * 0.5f;
    float outer = radius + half;
    int x0 = (int)std::floor(cx - outer - 1.f);
    int x1 = (int)std::ceil(cx + outer + 1.f);
    int y0 = (int)std::floor(cy - outer - 1.f);
    int y1 = (int)std::ceil(cy + outer + 1.f);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f) - cx;
            float dy = (y + 0.5f) - cy;
            float dist = std::sqrt(dx * dx + dy * dy);
            float cov = clamp01(half + 0.5f - std::fabs(dist - radius));
            blend(c, x, y, col, alpha, cov);
        }
    }
}

void drawLine(Canvas& c, float x0, float y0, float x1, float y1, float thickness, Color col, float alpha) {
    float half = thickness * 0.5f;
    float vx = x1 - x0, vy = y1 - y0;
    float len2 = vx * vx + vy * vy;
    int bx0 = (int)std::floor(std::min(x0, x1) - half - 1.f);
    int bx1 = (int)std::ceil(std::max(x0, x1) + half + 1.f);
    int by0 = (int)std::floor(std::min(y0, y1) - half - 1.f);
    int by1 = (int)std::ceil(std::max(y0, y1) + half + 1.f);
    for (int y = by0; y <= by1; ++y) {
        for (int x = bx0; x <= bx1; ++x) {
            float px = (x + 0.5f) - x0;
            float py = (y + 0.5f) - y0;
            float t = len2 > 0.f ? (px * vx + py * vy) / len2 : 0.f;
            t = clamp01(t);
            float dx = px - vx * t;
            float dy = py - vy * t;
            float dist = std::sqrt(dx * dx + dy * dy);
            float cov = clamp01(half + 0.5f - dist);
            blend(c, x, y, col, alpha, cov);
        }
    }
}

void drawRect(Canvas& c, float x0, float y0, float x1, float y1, Color col, float alpha) {
    if (x1 < x0) std::swap(x0, x1);
    if (y1 < y0) std::swap(y0, y1);
    int ix0 = (int)std::floor(x0 - 1.f);
    int ix1 = (int)std::ceil(x1 + 1.f);
    int iy0 = (int)std::floor(y0 - 1.f);
    int iy1 = (int)std::ceil(y1 + 1.f);
    for (int y = iy0; y <= iy1; ++y) {
        for (int x = ix0; x <= ix1; ++x) {
            float px = x + 0.5f, py = y + 0.5f;
            float dx = std::min(px - x0, x1 - px);
            float dy = std::min(py - y0, y1 - py);
            float d = std::min(dx, dy);
            float cov = clamp01(d + 0.5f);
            blend(c, x, y, col, alpha, cov);
        }
    }
}

void drawRectOutline(Canvas& c, float x0, float y0, float x1, float y1, float thickness, Color col, float alpha) {
    drawLine(c, x0, y0, x1, y0, thickness, col, alpha);
    drawLine(c, x1, y0, x1, y1, thickness, col, alpha);
    drawLine(c, x1, y1, x0, y1, thickness, col, alpha);
    drawLine(c, x0, y1, x0, y0, thickness, col, alpha);
}

void drawImage(Canvas& c, const RgbaImage& img, float cx, float cy, float targetSize, float alpha) {
    if (!img.valid || img.w <= 0 || img.h <= 0 || targetSize <= 0.f) return;
    float scale = targetSize / (float)std::max(img.w, img.h);
    float dw = img.w * scale;
    float dh = img.h * scale;
    float ox = cx - dw * 0.5f;
    float oy = cy - dh * 0.5f;
    int x0 = (int)std::floor(ox);
    int y0 = (int)std::floor(oy);
    int x1 = (int)std::ceil(ox + dw);
    int y1 = (int)std::ceil(oy + dh);
    if (x1 <= x0 || y1 <= y0) return;

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            float u = ((x + 0.5f) - ox) / dw * img.w - 0.5f;
            float v = ((y + 0.5f) - oy) / dh * img.h - 0.5f;
            if (u < 0.f) u = 0.f;
            if (v < 0.f) v = 0.f;
            if (u > img.w - 1.f) u = img.w - 1.f;
            if (v > img.h - 1.f) v = img.h - 1.f;
            int ix = (int)u, iy = (int)v;
            int ix1 = std::min(ix + 1, img.w - 1);
            int iy1 = std::min(iy + 1, img.h - 1);
            float fx = u - ix, fy = v - iy;

            auto sample = [&](int sx, int sy) -> uint32_t { return img.px[(size_t)sy * img.w + sx]; };
            uint32_t p00 = sample(ix, iy), p10 = sample(ix1, iy);
            uint32_t p01 = sample(ix, iy1), p11 = sample(ix1, iy1);
            auto ch = [](uint32_t p, int sh) { return (p >> sh) & 0xFF; };
            float r = (ch(p00,16)*(1-fx)+ch(p10,16)*fx)*(1-fy) + (ch(p01,16)*(1-fx)+ch(p11,16)*fx)*fy;
            float g = (ch(p00,8)*(1-fx)+ch(p10,8)*fx)*(1-fy) + (ch(p01,8)*(1-fx)+ch(p11,8)*fx)*fy;
            float b = (ch(p00,0)*(1-fx)+ch(p10,0)*fx)*(1-fy) + (ch(p01,0)*(1-fx)+ch(p11,0)*fx)*fy;
            float a = (ch(p00,24)*(1-fx)+ch(p10,24)*fx)*(1-fy) + (ch(p01,24)*(1-fx)+ch(p11,24)*fx)*fy;

            a *= alpha;               // a is 0..255 (image alpha scaled by opacity)
            if (a < 1.0f) continue;   // skip effectively-transparent pixels
            Color col{ (uint8_t)(r + 0.5f), (uint8_t)(g + 0.5f), (uint8_t)(b + 0.5f) };
            float cov = a / 255.0f;   // normalize to 0..1 coverage for blending
            blend(c, x, y, col, 1.0f, cov);
        }
    }
}