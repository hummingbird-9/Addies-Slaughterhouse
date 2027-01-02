// HummingbirdSRC - dependency-free PNG decoder (8-bit, non-interlaced)
// Uses the zlib port (-sUSE_ZLIB=1) for the DEFLATE stream inside IDAT.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hb {

namespace PngDecoder {

// Decodes a PNG file from disk into tightly packed RGBA8 pixels (width*height*4).
bool LoadRGBA(const char* path, std::vector<uint8_t>& outRgba, int& outWidth, int& outHeight,
              std::string* error = nullptr);

// Decodes a PNG held in memory into tightly packed RGBA8 pixels.
// Supports bit depth 8, non-interlaced images of colour types 0 (gray),
// 2 (RGB), 3 (palette), 4 (gray + alpha) and 6 (RGBA).
bool DecodeRGBA(const uint8_t* data, size_t size, std::vector<uint8_t>& outRgba, int& outWidth, int& outHeight,
                std::string* error = nullptr);

} // namespace PngDecoder

} // namespace hb
