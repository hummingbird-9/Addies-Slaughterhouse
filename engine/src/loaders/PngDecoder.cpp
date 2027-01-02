// HummingbirdSRC - dependency-free PNG decoder (8-bit, non-interlaced)
#include "PngDecoder.hpp"

#include <zlib.h>
#include <cstdio>
#include <cstring>

namespace hb {
namespace PngDecoder {

namespace {

uint32_t ReadBE32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

bool Fail(std::string* error, const char* message) {
    if (error) *error = message;
    return false;
}

int Paeth(int a, int b, int c) {
    int p = a + b - c;
    int pa = p > a ? p - a : a - p;
    int pb = p > b ? p - b : b - p;
    int pc = p > c ? p - c : c - p;
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

} // namespace

bool DecodeRGBA(const uint8_t* data, size_t size, std::vector<uint8_t>& outRgba, int& outWidth, int& outHeight,
                std::string* error) {
    static const uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (!data || size < 8 + 25 || std::memcmp(data, kSignature, 8) != 0) return Fail(error, "not a PNG file");

    int width = 0;
    int height = 0;
    int bitDepth = 0;
    int colorType = -1;
    int interlace = 0;
    bool haveHeader = false;
    std::vector<uint8_t> palette;
    std::vector<uint8_t> paletteAlpha;
    std::vector<uint8_t> compressed;
    bool transparentKey = false;
    uint32_t keyR = 0, keyG = 0, keyB = 0;

    size_t pos = 8;
    while (pos + 12 <= size) {
        uint32_t length = ReadBE32(data + pos);
        const uint8_t* type = data + pos + 4;
        const uint8_t* chunk = data + pos + 8;
        if (pos + 12 + (size_t)length > size) return Fail(error, "truncated PNG chunk");
        if (std::memcmp(type, "IHDR", 4) == 0) {
            if (length < 13) return Fail(error, "bad IHDR chunk");
            width = (int)ReadBE32(chunk);
            height = (int)ReadBE32(chunk + 4);
            bitDepth = chunk[8];
            colorType = chunk[9];
            int compression = chunk[10];
            int filter = chunk[11];
            interlace = chunk[12];
            if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return Fail(error, "bad PNG size");
            if (bitDepth != 8) return Fail(error, "only 8-bit PNG files are supported");
            if (compression != 0 || filter != 0) return Fail(error, "unsupported PNG compression");
            if (interlace != 0) return Fail(error, "interlaced PNG files are not supported");
            if (colorType != 0 && colorType != 2 && colorType != 3 && colorType != 4 && colorType != 6)
                return Fail(error, "unsupported PNG colour type");
            haveHeader = true;
        } else if (std::memcmp(type, "PLTE", 4) == 0) {
            palette.assign(chunk, chunk + length);
        } else if (std::memcmp(type, "tRNS", 4) == 0) {
            if (colorType == 3) {
                paletteAlpha.assign(chunk, chunk + length);
            } else if (colorType == 0 && length >= 2) {
                transparentKey = true;
                keyR = keyG = keyB = ((uint32_t)chunk[0] << 8) | chunk[1];
            } else if (colorType == 2 && length >= 6) {
                transparentKey = true;
                keyR = ((uint32_t)chunk[0] << 8) | chunk[1];
                keyG = ((uint32_t)chunk[2] << 8) | chunk[3];
                keyB = ((uint32_t)chunk[4] << 8) | chunk[5];
            }
        } else if (std::memcmp(type, "IDAT", 4) == 0) {
            compressed.insert(compressed.end(), chunk, chunk + length);
        } else if (std::memcmp(type, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + (size_t)length;
    }
    if (!haveHeader) return Fail(error, "PNG has no IHDR chunk");
    if (compressed.empty()) return Fail(error, "PNG has no image data");

    int channels = 1;
    switch (colorType) {
        case 0: channels = 1; break;
        case 2: channels = 3; break;
        case 3: channels = 1; break;
        case 4: channels = 2; break;
        case 6: channels = 4; break;
    }
    if (colorType == 3 && palette.empty()) return Fail(error, "palette PNG has no PLTE chunk");

    const size_t stride = (size_t)width * (size_t)channels;
    const size_t rawSize = (size_t)height * (stride + 1);
    std::vector<uint8_t> raw(rawSize);
    uLongf destLen = (uLongf)rawSize;
    int zr = uncompress(raw.data(), &destLen, compressed.data(), (uLong)compressed.size());
    if (zr != Z_OK || destLen != (uLongf)rawSize) return Fail(error, "failed to inflate PNG image data");

    // Undo the per-scanline filters (PNG spec section 9).
    std::vector<uint8_t> pixels((size_t)height * stride, 0);
    for (int y = 0; y < height; ++y) {
        const uint8_t* src = raw.data() + (size_t)y * (stride + 1);
        uint8_t filter = src[0];
        const uint8_t* in = src + 1;
        uint8_t* row = pixels.data() + (size_t)y * stride;
        const uint8_t* prev = y > 0 ? pixels.data() + (size_t)(y - 1) * stride : nullptr;
        for (size_t x = 0; x < stride; ++x) {
            int a = x >= (size_t)channels ? row[x - channels] : 0;
            int b = prev ? prev[x] : 0;
            int c = (prev && x >= (size_t)channels) ? prev[x - channels] : 0;
            int v = in[x];
            switch (filter) {
                case 0: break;
                case 1: v = (v + a) & 0xFF; break;
                case 2: v = (v + b) & 0xFF; break;
                case 3: v = (v + ((a + b) >> 1)) & 0xFF; break;
                case 4: v = (v + Paeth(a, b, c)) & 0xFF; break;
                default: return Fail(error, "bad PNG scanline filter");
            }
            row[x] = (uint8_t)v;
        }
    }

    outRgba.assign((size_t)width * height * 4, 255);
    for (int y = 0; y < height; ++y) {
        const uint8_t* row = pixels.data() + (size_t)y * stride;
        uint8_t* dst = outRgba.data() + (size_t)y * width * 4;
        for (int x = 0; x < width; ++x) {
            const uint8_t* p = row + (size_t)x * channels;
            uint8_t* o = dst + (size_t)x * 4;
            switch (colorType) {
                case 0:
                    o[0] = o[1] = o[2] = p[0];
                    o[3] = (transparentKey && p[0] == keyR) ? 0 : 255;
                    break;
                case 2:
                    o[0] = p[0]; o[1] = p[1]; o[2] = p[2];
                    o[3] = (transparentKey && p[0] == keyR && p[1] == keyG && p[2] == keyB) ? 0 : 255;
                    break;
                case 3: {
                    size_t idx = (size_t)p[0] * 3;
                    if (idx + 2 < palette.size()) {
                        o[0] = palette[idx]; o[1] = palette[idx + 1]; o[2] = palette[idx + 2];
                    } else {
                        o[0] = o[1] = o[2] = 0;
                    }
                    o[3] = p[0] < paletteAlpha.size() ? paletteAlpha[p[0]] : 255;
                    break;
                }
                case 4:
                    o[0] = o[1] = o[2] = p[0];
                    o[3] = p[1];
                    break;
                case 6:
                    o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = p[3];
                    break;
            }
        }
    }
    outWidth = width;
    outHeight = height;
    return true;
}

bool LoadRGBA(const char* path, std::vector<uint8_t>& outRgba, int& outWidth, int& outHeight, std::string* error) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return Fail(error, (std::string("cannot open ") + path).c_str());
    std::fseek(f, 0, SEEK_END);
    long length = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (length <= 0) {
        std::fclose(f);
        return Fail(error, "empty PNG file");
    }
    std::vector<uint8_t> bytes((size_t)length);
    size_t got = std::fread(bytes.data(), 1, (size_t)length, f);
    std::fclose(f);
    if (got != (size_t)length) return Fail(error, "failed to read PNG file");
    return DecodeRGBA(bytes.data(), bytes.size(), outRgba, outWidth, outHeight, error);
}

} // namespace PngDecoder
} // namespace hb
