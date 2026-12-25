#pragma once

#include <Arduino.h>
#include <vector>

#define MIDI_CHANNEL_OMNI 0

namespace MIDI_NAMESPACE {

struct SentCC {
    uint8_t cc;
    uint8_t value;
    uint8_t channel;
};

template <typename Transport>
class SerialMIDI {
public:
    explicit SerialMIDI(Transport &) {}
};

template <typename SerialTransport>
class MidiInterface {
public:
    using CCCallback = void (*)(uint8_t, uint8_t, uint8_t);
    using SysExCallback = void (*)(byte *, unsigned);

    static inline CCCallback lastCCCB = nullptr;
    static inline SysExCallback lastSysExCB = nullptr;
    static inline std::vector<SentCC> sentCCs;
    static inline std::vector<std::vector<byte>> sentSysEx;

    explicit MidiInterface(SerialTransport &) {}

    void begin(uint8_t) {}
    void turnThruOff() {}
    void setHandleControlChange(CCCallback cb) { lastCCCB = cb; }
    void setHandleSystemExclusive(SysExCallback cb) { lastSysExCB = cb; }
    void read() {}

    void sendControlChange(uint8_t cc, uint8_t value, uint8_t channel) {
        sentCCs.push_back({cc, value, channel});
    }

    void sendSysEx(unsigned length, const byte *array, bool inArrayContainsBoundaries = false) {
        std::vector<byte> msg;
        if (!inArrayContainsBoundaries) msg.push_back(0xF0);
        msg.insert(msg.end(), array, array + length);
        if (!inArrayContainsBoundaries) msg.push_back(0xF7);
        sentSysEx.push_back(msg);
    }

    static void resetCaptures() {
        sentCCs.clear();
        sentSysEx.clear();
    }
};

} // namespace MIDI_NAMESPACE
