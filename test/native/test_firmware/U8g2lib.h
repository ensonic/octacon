#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

static const uint8_t u8g2_font_NokiaSmallPlain_tf[] = {0};

class U8G2 {
public:
    struct BoxCall { unsigned x, y, w, h; };
    struct StrCall { unsigned x, y; std::string text; };
    struct TriCall { unsigned x0, y0, x1, y1, x2, y2; };
    struct LineCall { unsigned x0, y0, x1, y1; };

    std::vector<BoxCall> boxes;
    std::vector<StrCall> strings;
    std::vector<TriCall> triangles;
    std::vector<LineCall> lines;
    unsigned updateCount = 0;

    void begin() {}
    void sendF(const char *, ...) {}
    void setContrast(uint8_t) {}
    void setFont(const uint8_t *) {}
    void setFontMode(uint8_t) {}
    void setDrawColor(uint8_t) {}
    void setClipWindow(unsigned, unsigned, unsigned, unsigned) {}
    void setMaxClipWindow() {}

    void clearBuffer() {
        boxes.clear();
        strings.clear();
        triangles.clear();
        lines.clear();
    }
    void drawFrame(unsigned, unsigned, unsigned, unsigned) {}
    void drawBox(unsigned x, unsigned y, unsigned w, unsigned h) {
        boxes.push_back({x, y, w, h});
    }
    void drawStr(unsigned x, unsigned y, const char *s) {
        strings.push_back({x, y, s ? s : ""});
    }
    void drawStrX2(unsigned x, unsigned y, const char *s) {
        strings.push_back({x, y, s ? s : ""});
    }
    void drawPixel(unsigned, unsigned) {}
    void drawTriangle(unsigned x0, unsigned y0, unsigned x1, unsigned y1, unsigned x2, unsigned y2) {
        triangles.push_back({x0, y0, x1, y1, x2, y2});
    }
    void drawLine(unsigned x0, unsigned y0, unsigned x1, unsigned y1) {
        lines.push_back({x0, y0, x1, y1});
    }
    unsigned getStrWidth(const char *s) const {
        // Deterministic 6 px/char: 21 chars = 126 px (<128), 22 chars = 132 px (>=128)
        return s ? static_cast<unsigned>(std::strlen(s) * 6U) : 0U;
    }
    void updateDisplay() { updateCount++; }
};
