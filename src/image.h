#pragma once
#include "raster.h"
#include <string>

// Loads a PNG (or other WIC-supported image) preserving alpha. Returns false on
// any failure (missing file, unsupported/corrupt data). out is left empty on failure.
bool loadPng(const std::wstring& path, RgbaImage& out);