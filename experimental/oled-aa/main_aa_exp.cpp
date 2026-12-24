// Temporary OLED temporal anti-aliasing / grayscale experiment on Core 1 (exp/oled-aa)

#include <Arduino.h>
#include <hardware/spi.h>
#include <hardware/gpio.h>
#include <config.h>
#include <hw.v2.h>
#include "aa_demo_planes.h"

static const uint8_t PIN_DC = D22;
static const uint8_t PIN_CS_RIGHT = D17;
static const uint8_t PIN_RST_RIGHT = D16;
static const uint8_t PIN_CS_LEFT = D21;
static const uint8_t PIN_RST_LEFT = D20;

static const uint32_t OLED_SPI_HZ = 6000000UL; // ~5.77 MHz actual, clean on both 200mm cables

// Shared state: Core 0 writes config, Core 1 owns SPI0 exclusively
static volatile int numPlanes = 3;         // start in 3-plane (2 grays: 33%/67%)
static volatile bool refreshOn = true;
static volatile uint32_t periodUs = 6941;  // ultra-fine range 6850..7050 us via Knob 0
static volatile uint8_t targetContrast = 200;
static volatile bool contrastDirty = false;
static volatile int32_t phaseNudgeUs = 0;
static volatile uint32_t lastXferUs = 0;
static volatile bool core1Ready = false;

static unsigned knobJitterEvents = 0;
static unsigned long capMin = 999999, capMax = 0;

static void oledCmd(uint8_t cs, const uint8_t *cmds, size_t len) {
    digitalWrite(PIN_DC, LOW);
    digitalWrite(cs, LOW);
    delayMicroseconds(1);
    spi_write_blocking(spi0, cmds, len);
    delayMicroseconds(1);
    digitalWrite(cs, HIGH);
}

static void oledData(uint8_t cs, const uint8_t *data, size_t len) {
    digitalWrite(PIN_DC, HIGH);
    digitalWrite(cs, LOW);
    delayMicroseconds(1);
    spi_write_blocking(spi0, data, len);
    delayMicroseconds(1);
    digitalWrite(cs, HIGH);
}

static void oledInit(uint8_t cs, uint8_t rst) {
    pinMode(rst, OUTPUT);
    digitalWrite(rst, HIGH);
    delay(5);
    digitalWrite(rst, LOW);
    delay(20);
    digitalWrite(rst, HIGH);
    delay(20);

    static const uint8_t initSeq[] = {
        0xAE,       // display off
        0xD5, 0xF0, // max osc freq, divide=1 (~144 Hz internal refresh)
        0xA8, 0x3F, // multiplex ratio = 64
        0xD3, 0x00, // display offset = 0
        0x40,       // display start line = 0
        0x20, 0x00, // horizontal addressing mode
        0xA1,       // segment remap
        0xC8,       // COM scan direction
        0xDA, 0x12, // COM pins config
        0x81, 0xC8, // contrast = 200
        0xD9, 0x22, // pre-charge period
        0xDB, 0x20, // VCOMH deselect level
        0x2E,       // deactivate scroll
        0xA4,       // output RAM to display
        0xA6,       // normal display
        0xAF,       // display on
    };
    oledCmd(cs, initSeq, sizeof(initSeq));
}

static void oledSetWindow(uint8_t cs) {
    static const uint8_t win[] = {
        0x21, 0, 127,
        0x22, 0, 7,
    };
    oledCmd(cs, win, sizeof(win));
}

static uint32_t pushPlanes(uint8_t planeIdx, int planes) {
    const uint8_t *leftBuf = (planes == 2) ? leftPlanes2[planeIdx] : leftPlanes3[planeIdx];
    const uint8_t *rightBuf = (planes == 2) ? rightPlanes2[planeIdx] : rightPlanes3[planeIdx];

    uint32_t t0 = micros();
    oledSetWindow(PIN_CS_LEFT);
    oledData(PIN_CS_LEFT, leftBuf, 1024);
    oledSetWindow(PIN_CS_RIGHT);
    oledData(PIN_CS_RIGHT, rightBuf, 1024);
    return micros() - t0;
}

// === Core 1: dedicated jitter-free SPI display refresh ===
void setup1() {
    pinMode(PIN_DC, OUTPUT);
    pinMode(PIN_CS_LEFT, OUTPUT);
    digitalWrite(PIN_CS_LEFT, HIGH);
    pinMode(PIN_CS_RIGHT, OUTPUT);
    digitalWrite(PIN_CS_RIGHT, HIGH);

    spi_init(spi0, OLED_SPI_HZ);
    spi_set_format(spi0, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(18, GPIO_FUNC_SPI);
    gpio_set_function(19, GPIO_FUNC_SPI);

    oledInit(PIN_CS_LEFT, PIN_RST_LEFT);
    oledInit(PIN_CS_RIGHT, PIN_RST_RIGHT);
    lastXferUs = pushPlanes(0, numPlanes);
    core1Ready = true;
}

void loop1() {
    static uint8_t planeIdx = 0;
    static uint32_t nextPlaneUs = 0;
    static bool wasOn = true;

    if (nextPlaneUs == 0) {
        nextPlaneUs = micros();
    }

    if (contrastDirty) {
        uint8_t cmd[] = { 0x81, targetContrast };
        oledCmd(PIN_CS_LEFT, cmd, sizeof(cmd));
        oledCmd(PIN_CS_RIGHT, cmd, sizeof(cmd));
        contrastDirty = false;
    }

    if (!refreshOn) {
        if (wasOn) {
            pushPlanes(0, numPlanes);
            wasOn = false;
        }
        delay(5);
        nextPlaneUs = micros();
        return;
    }
    wasOn = true;

    if (phaseNudgeUs != 0) {
        nextPlaneUs += (uint32_t)phaseNudgeUs;
        phaseNudgeUs = 0;
    }

    // Tight phase-locked wait on Core 1 (sub-microsecond jitter)
    while ((int32_t)(micros() - nextPlaneUs) < 0) {
        tight_loop_contents();
    }

    uint32_t p = periodUs;
    nextPlaneUs += p;
    // Guard against falling behind if period < xfer time
    uint32_t now = micros();
    if ((int32_t)(now - nextPlaneUs) > (int32_t)p) {
        nextPlaneUs = now + p;
    }

    int planes = numPlanes;
    if (planeIdx >= planes) planeIdx = 0;
    lastXferUs = pushPlanes(planeIdx, planes);
    planeIdx = (planeIdx + 1) % planes;
}

// === Core 0: knobs, capsense, debug logging ===
static void valueCB(unsigned int ix, int value, int delta) {
    if (ix == 0) {
        // Ultra-fine range: 6850..7050 us (~0.7 us per min knob step!)
        periodUs = 6850 + (uint32_t)((value * 200UL) / VAL_MAX);
        dbg.printf("Period = %lu us (%.2f Hz plane, %.2f Hz full)\n",
            (unsigned long)periodUs, 1e6f / periodUs, 1e6f / (periodUs * numPlanes));
    } else if (ix == 1) {
        targetContrast = (uint8_t)(16 + (value * 239UL) / VAL_MAX);
        contrastDirty = true;
        dbg.printf("Contrast = %u\n", (unsigned)targetContrast);
    } else {
        knobJitterEvents++;
    }
}

static void buttonCB(unsigned int ix, int state) {
    if (!state) return;
    if (ix == 0) {
        phaseNudgeUs = 500; // nudge phase by +0.5 ms
        dbg.println("Phase nudge +500 us");
    } else if (ix == 1) {
        numPlanes = (numPlanes == 2) ? 3 : 2;
        dbg.printf("Planes = %d (%s)\n", (int)numPlanes,
            numPlanes == 2 ? "1 gray 50%" : "2 grays 33%/67%");
    } else if (ix == 2) {
        refreshOn = !refreshOn;
        dbg.printf("ContinuousRefresh = %s\n", refreshOn ? "ON" : "OFF");
    }
}

void setup() {
    leds.begin();
    Serial.begin(115200);
    dbg.init();
    dbg.println("=== Core-1 OLED AA Calibration ===");
    dbg.println("USB Serial cmds: T=<us>, P=<2|3>, N=<nudge_us>, C=<contrast>");

    pinMode(LED_BUILTIN, OUTPUT);
    while (!core1Ready) {
        delay(5);
    }
    delay(100);

    knobs.setLimits(0, VAL_MAX);
    knobs.setValue(0);
    // Seed Knob0 to 6941 us and Knob1 to contrast 200
    knobs.setValue(0, (int)((91UL * VAL_MAX) / 200UL));
    knobs.setValue(1, (int)((184UL * VAL_MAX) / 239UL));
    knobs.attachButtonCallback(buttonCB);
    knobs.attachValueCallback(valueCB);
    knobs.begin();
    knobs.setActive(true);

    capsense.begin();
    leds.setBrightness(0.15);
    dbg.printf("Core1 ready, dual xfer @ 5.77MHz: %lu us\n", (unsigned long)lastXferUs);
}

void loop() {
    // Host calibration commands over USB CDC (/dev/ttyACM0): e.g. "T=6950\n"
    static char cmdBuf[32];
    static size_t cmdLen = 0;
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n' || c == '\r') {
            cmdBuf[cmdLen] = '\0';
            if (cmdLen >= 3 && cmdBuf[1] == '=') {
                long v = atol(cmdBuf + 2);
                if (cmdBuf[0] == 'T' && v >= 2000 && v <= 15000) {
                    periodUs = (uint32_t)v;
                    dbg.printf("CMD Period = %lu us\n", (unsigned long)periodUs);
                } else if (cmdBuf[0] == 'P' && (v == 2 || v == 3)) {
                    numPlanes = (int)v;
                    dbg.printf("CMD Planes = %d\n", (int)numPlanes);
                } else if (cmdBuf[0] == 'N') {
                    phaseNudgeUs = (int32_t)v;
                } else if (cmdBuf[0] == 'C' && v >= 1 && v <= 255) {
                    targetContrast = (uint8_t)v;
                    contrastDirty = true;
                }
            }
            cmdLen = 0;
        } else if (cmdLen < sizeof(cmdBuf) - 1) {
            cmdBuf[cmdLen++] = c;
        }
    }

    unsigned long m = millis();
    static unsigned long tk = 0;
    if (m - tk >= 20) {
        knobs.tick();
        unsigned long csv = capsense.touch();
        if (csv < capMin) capMin = csv;
        if (csv > capMax) capMax = csv;
        tk = m;
    }

    static unsigned long tlog = 0;
    if (m - tlog >= 2000) {
        dbg.printf("C1 p=%d T=%lu x=%lu %s | cap=%lu..%lu j=%u\n",
            (int)numPlanes, (unsigned long)periodUs, (unsigned long)lastXferUs,
            refreshOn ? "ON" : "OFF", capMin, capMax, knobJitterEvents);
        capMin = 999999;
        capMax = 0;
        knobJitterEvents = 0;
        tlog = m;
    }
}
