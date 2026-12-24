// debug logging

#include <debug.h>

Debug::Debug(pin_size_t rx, pin_size_t tx, unsigned long baud, SerialUART *serial) : serial(serial), rx(rx), tx(tx), baud(baud) {}

void Debug::init() {
    if (!serial) return;

    serial->setRX(rx);
    serial->setTX(tx);
    serial->begin(baud);
    while (!*serial); // wait for serial attach
}

void Debug::println(const char* s) {
    if (!serial) return;

    serial->println(s);
}

void Debug::printf(const char* fmt, ...) {
    if (!serial) return;

    // meh there is no vprintf, so copy the from Print.cpp (and yes,
    // there is a todo about the author wondering why the need to copy it)
    va_list arg;
    va_start(arg, fmt);
    char temp[80];
    int n = vsnprintf(temp, sizeof(temp), fmt, arg);
    va_end(arg);
    if (n <= 0) return;
    size_t len = (size_t)n;
    if (len >= sizeof(temp)) {
        // lets simply truncate, this is for logging ...
        len = sizeof(temp) - 1;
    }
    serial->write((const uint8_t*) temp, len);
}