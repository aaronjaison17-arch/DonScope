#include "image.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <vector>

using Microsoft::WRL::ComPtr;

bool loadPng(const std::wstring& path, RgbaImage& out) {
    out = RgbaImage();
    if (path.empty()) return false;

    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                 IID_PPV_ARGS(&factory))))
        return false;

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnDemand, &decoder)))
        return false;

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter)))
        return false;

    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame)))
        return false;

    if (FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
        return false;

    UINT w = 0, h = 0;
    if (FAILED(converter->GetSize(&w, &h)))
        return false;
    if (w == 0 || h == 0)
        return false;
    if (w > 8192 || h > 8192)
        return false; // guard against decompression bombs

    out.w = (int)w;
    out.h = (int)h;
    out.px.resize((size_t)w * (size_t)h);

    WICRect rc{ 0, 0, (INT)w, (INT)h };
    if (FAILED(converter->CopyPixels(&rc, w * 4, (UINT)(out.px.size() * 4),
                                     (BYTE*)out.px.data())))
    {
        out = RgbaImage();
        return false;
    }

    // WIC 32bppRGBA in memory is R,G,B,A byte order. Convert to our 0xAARRGGBB
    // (alpha in high byte) layout for consistent sampling.
    for (size_t i = 0; i < out.px.size(); ++i) {
        uint32_t v = out.px[i];
        uint8_t r = (uint8_t)(v & 0xFF);
        uint8_t g = (uint8_t)((v >> 8) & 0xFF);
        uint8_t b = (uint8_t)((v >> 16) & 0xFF);
        uint8_t a = (uint8_t)((v >> 24) & 0xFF);
        out.px[i] = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    }

    out.valid = true;
    return true;
}