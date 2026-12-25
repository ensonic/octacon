#pragma once

#include <cstdint>
#include <vector>

struct RgbColor {
    uint8_t R, G, B;
    RgbColor(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0) : R(r), G(g), B(b) {}
};

struct HslColor {
    float H = 0.0f, S = 0.0f, L = 0.5f;
    HslColor() = default;
    explicit HslColor(const RgbColor &) : H(0.0f), S(1.0f), L(0.5f) {}
};

struct NeoRgbFeature {};
struct NeoGrbFeature {};
struct Rp2040x4Pio1Ws2812xMethod {};

template <typename Feature, typename Method>
class NeoPixelBus {
public:
    std::vector<HslColor> pixels;
    unsigned showCount = 0;

    NeoPixelBus(uint16_t count, uint8_t) : pixels(count) {}
    void Begin() {}
    uint16_t PixelCount() const { return static_cast<uint16_t>(pixels.size()); }
    void SetPixelColor(uint16_t i, const HslColor &c) {
        if (i < pixels.size()) pixels[i] = c;
    }
    void Show() { showCount++; }
};
