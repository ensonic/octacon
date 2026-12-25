#pragma once

#include <Arduino.h>

class Adafruit_USBD_MIDI {
public:
    bool begin() { return true; }
};

class TinyUSBDeviceStub {
public:
    void setManufacturerDescriptor(const char *) {}
    void setProductDescriptor(const char *) {}
    bool mounted() const { return true; }
};

inline TinyUSBDeviceStub TinyUSBDevice;
