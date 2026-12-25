#pragma once

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using byte = uint8_t;
using pin_size_t = uint8_t;

class String {
public:
    String() = default;
    String(const char *s) : s_(s ? s : "") {}
    String(const char *s, unsigned len) : s_(s ? std::string(s, len) : "") {}
    const char *c_str() const { return s_.c_str(); }
    size_t length() const { return s_.size(); }
    bool operator==(const char *other) const { return s_ == (other ? other : ""); }
    bool operator==(const String &other) const { return s_ == other.s_; }
    String operator+(const String &other) const { return String((s_ + other.s_).c_str()); }
private:
    std::string s_;
};

class SerialUART {
public:
    pin_size_t rx = 0, tx = 0;
    unsigned long baud = 0;
    bool started = false;
    std::string output;
    size_t lastWriteLen = 0;

    void setRX(pin_size_t p) { rx = p; }
    void setTX(pin_size_t p) { tx = p; }
    void begin(unsigned long b) { baud = b; started = true; }
    explicit operator bool() const { return started; }

    void println(const char *s) {
        if (s) output += s;
        output += "\n";
    }
    size_t write(const uint8_t *buf, size_t len) {
        lastWriteLen = len;
        output.append(reinterpret_cast<const char *>(buf), len);
        return len;
    }
    void clear() {
        output.clear();
        lastWriteLen = 0;
    }
};

inline unsigned long fakeMillis = 0;
inline int lastAdcResolution = 0;
inline unsigned int lastDelayUs = 0;

inline unsigned long millis() { return fakeMillis; }
inline void delay(unsigned long) {}
inline void delayMicroseconds(unsigned int us) { lastDelayUs = us; }
inline void analogReadResolution(int bits) { lastAdcResolution = bits; }
