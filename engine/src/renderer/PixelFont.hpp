// HummingbirdSRC - built-in 5x7 pixel font for procedural sign textures
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hb {
namespace PixelFont {

// Draws `text` into an RGBA8 buffer (row 0 = top). Returns the drawn width.
int DrawText(std::vector<uint8_t>& rgba, int canvasW, int canvasH, int x, int y, int scale,
             const std::string& text, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
int MeasureWidth(const std::string& text, int scale);
int MeasureHeight(int scale);

} // namespace PixelFont
} // namespace hb
