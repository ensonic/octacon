#pragma once

#include <cstdint>
#include <vector>

namespace admux {

class Mux {
public:
    int16_t values[8] = {0};
    int8_t *sharedChannel = nullptr;
    int8_t localChannel = 0;
    // Optional per-channel read sequence; once exhausted, falls back to values[ch]
    mutable std::vector<int16_t> sequence[8];
    mutable size_t seqIndex[8] = {0};

    void clearSequences() {
        for (int i = 0; i < 8; i++) {
            sequence[i].clear();
            seqIndex[i] = 0;
        }
    }

    int8_t channel(int8_t ch) {
        if (sharedChannel) *sharedChannel = ch;
        localChannel = ch;
        return 0;
    }

    int16_t read() const {
        int8_t ch = sharedChannel ? *sharedChannel : localChannel;
        if (ch < 0 || ch >= 8) return 0;
        if (seqIndex[ch] < sequence[ch].size()) {
            return sequence[ch][seqIndex[ch]++];
        }
        return values[ch];
    }
};

} // namespace admux
