#pragma once

#include <cstdint>

namespace admux {

class Mux {
public:
    int16_t values[8] = {0};
    int8_t *sharedChannel = nullptr;
    int8_t localChannel = 0;

    int8_t channel(int8_t ch) {
        if (sharedChannel) *sharedChannel = ch;
        localChannel = ch;
        return 0;
    }

    int16_t read() const {
        int8_t ch = sharedChannel ? *sharedChannel : localChannel;
        if (ch < 0 || ch >= 8) return 0;
        return values[ch];
    }
};

} // namespace admux
