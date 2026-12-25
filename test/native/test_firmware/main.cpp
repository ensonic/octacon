#include <unity.h>
#include <Arduino.h>
#include <Mux.h>
#include <U8g2lib.h>
#include <NeoPixelBus.h>
#include <Adafruit_TinyUSB.h>
#include <MIDI.h>

// Compile the actual production firmware modules against the native test mocks
#include "../../../src/debug.cpp"
#include "../../../src/knobs.cpp"
#include "../../../src/leds.cpp"
#include "../../../src/ui.cpp"
#include "../../../src/midi_io.cpp"

// Global hardware instances expected by production modules
static SerialUART fakeSerial;
Debug dbg(5, 4, 115200UL, &fakeSerial);

static int8_t sharedMuxCh = 0;
static admux::Mux muxA, muxB, muxBtn;
static int8_t testKmap[8] = {0, 1, 2, 3, 7, 6, 5, 4};
Knobs knobs(&muxA, &muxB, &muxBtn, testKmap);

static LedStripType strip1(4, 0);
static LedStripType strip2(4, 1);
Leds leds(&strip1, &strip2);

static U8G2 oledRight, oledLeft;
UI ui(&oledRight, &oledLeft);

MidiIO mio;

// Captured callbacks from Knobs
static int valCbCount = 0;
static unsigned lastValIx = 0;
static int lastVal = 0;
static int lastDelta = 0;

static int btnCbCount = 0;
static unsigned lastBtnIx = 0;
static int lastBtnState = -1;

static void testValCB(unsigned ix, int value, int delta) {
    valCbCount++;
    lastValIx = ix;
    lastVal = value;
    lastDelta = delta;
}

static void testBtnCB(unsigned ix, int state) {
    btnCbCount++;
    lastBtnIx = ix;
    lastBtnState = state;
}

static void resetHardwareState() {
    fakeMillis = 1000;
    fakeSerial.clear();
    dbg.init();

    sharedMuxCh = 0;
    lastDelayUs = 0;
    muxA.clearSequences();
    muxB.clearSequences();
    muxBtn.clearSequences();
    muxA.sharedChannel = &sharedMuxCh;
    muxB.sharedChannel = &sharedMuxCh;
    muxBtn.sharedChannel = &sharedMuxCh;
    for (int i = 0; i < 8; i++) {
        // Resting angle: va=0 (2048), vb=+1 (4095); button released (INPUT_PULLUP = 1)
        muxA.values[i] = 2048;
        muxB.values[i] = 4095;
        muxBtn.values[i] = 1;
    }

    valCbCount = 0;
    btnCbCount = 0;
    lastBtnState = -1;

    // Reconstruct Knobs/UI fresh for each test
    knobs = Knobs(&muxA, &muxB, &muxBtn, testKmap);
    knobs.setLimits(0, VAL_MAX);
    knobs.setValue(0);
    knobs.attachValueCallback(testValCB);
    knobs.attachButtonCallback(testBtnCB);
    knobs.begin();

    oledLeft.clearBuffer();
    oledRight.clearBuffer();
    oledLeft.updateCount = 0;
    oledRight.updateCount = 0;
    ui = UI(&oledRight, &oledLeft);
    ui.begin();

    strip1.showCount = 0;
    strip2.showCount = 0;
    leds = Leds(&strip1, &strip2);
    leds.setFlash(knobs.getClipped());
    leds.begin();

    using MI = MIDI_NAMESPACE::MidiInterface<MIDI_NAMESPACE::SerialMIDI<Adafruit_USBD_MIDI>>;
    MI::resetCaptures();
    mio.init();
}

void setUp(void) {
    resetHardwareState();
}

void tearDown(void) {}

// --- Debug::printf regression tests ---

void test_debug_printf_truncates_without_overread() {
    fakeSerial.clear();
    // 120 'A' characters exceeds temp[80]
    std::string longStr(120, 'A');
    dbg.printf("%s", longStr.c_str());

    // Must write at most sizeof(temp) - 1 = 79 bytes (never 120!)
    TEST_ASSERT_EQUAL_UINT(79, fakeSerial.lastWriteLen);
    TEST_ASSERT_EQUAL_UINT(79, fakeSerial.output.size());
    TEST_ASSERT_EQUAL_STRING(std::string(79, 'A').c_str(), fakeSerial.output.c_str());
}

// --- Knobs regression tests ---

void test_knobs_begin_has_no_startup_transient_or_callbacks() {
    // setUp ran knobs.setValue(0) + knobs.begin() with arbitrary resting ADC angles
    TEST_ASSERT_EQUAL_INT(0, valCbCount);
    TEST_ASSERT_EQUAL_INT(0, btnCbCount);
    for (unsigned i = 0; i < numParams; i++) {
        TEST_ASSERT_EQUAL_INT(0, knobs.getValue(i));
    }

    // Activate and tick with unchanged ADC: still zero movement / zero button events
    knobs.setActive(true);
    for (int t = 0; t < 5; t++) {
        fakeMillis += 20;
        knobs.tick();
    }
    TEST_ASSERT_EQUAL_INT(0, valCbCount);
    TEST_ASSERT_EQUAL_INT(0, btnCbCount);
}

void test_knobs_inactive_tracks_shaft_without_mutating_values() {
    knobs.setValue(0, 5000);
    knobs.setActive(false);

    // Turn knob 0 CW while inactive
    muxA.values[testKmap[0]] = 3000;
    muxB.values[testKmap[0]] = 3000;
    for (int t = 0; t < 5; t++) {
        fakeMillis += 20;
        knobs.tick();
    }
    TEST_ASSERT_EQUAL_INT(0, valCbCount);
    TEST_ASSERT_EQUAL_INT(5000, knobs.getValue(0));
    TEST_ASSERT_FALSE(knobs.getClipped()[0]);

    // Now activate without moving shaft further -> must NOT jump!
    knobs.setActive(true);
    fakeMillis += 20;
    knobs.tick();
    TEST_ASSERT_EQUAL_INT(0, valCbCount);
    TEST_ASSERT_EQUAL_INT(5000, knobs.getValue(0));
}

void test_knobs_active_low_button_polarity() {
    knobs.setActive(true);
    // Press knob 2 button (INPUT_PULLUP -> LOW = 0)
    muxBtn.values[testKmap[2]] = 0;
    fakeMillis += 20;
    knobs.tick();
    TEST_ASSERT_EQUAL_INT(1, btnCbCount);
    TEST_ASSERT_EQUAL_UINT(2, lastBtnIx);
    TEST_ASSERT_EQUAL_INT(1, lastBtnState); // press = 1

    // Release knob 2 button (HIGH = 1)
    muxBtn.values[testKmap[2]] = 1;
    fakeMillis += 20;
    knobs.tick();
    TEST_ASSERT_EQUAL_INT(2, btnCbCount);
    TEST_ASSERT_EQUAL_UINT(2, lastBtnIx);
    TEST_ASSERT_EQUAL_INT(0, lastBtnState); // release = 0
}

void test_knobs_setvalue_bounds_clamping_and_guard() {
    // Out-of-bounds index safely rejected
    TEST_ASSERT_FALSE(knobs.setValue(numParams, 100));
    TEST_ASSERT_EQUAL_INT(0, knobs.getValue(numParams));

    // Clamping to [0, VAL_MAX]
    TEST_ASSERT_TRUE(knobs.setValue(1, -50));
    TEST_ASSERT_EQUAL_INT(0, knobs.getValue(1));
    TEST_ASSERT_TRUE(knobs.setValue(1, VAL_MAX + 500));
    TEST_ASSERT_EQUAL_INT(VAL_MAX, knobs.getValue(1));

    // Simulate user turn on knob 0, then verify 100ms guard blocks DAW overwrite
    knobs.setActive(true);
    muxA.values[testKmap[0]] = 3500;
    muxB.values[testKmap[0]] = 2048;
    fakeMillis += 20;
    knobs.tick();
    int afterTurn = knobs.getValue(0);
    TEST_ASSERT_GREATER_THAN_INT(0, afterTurn);

    fakeMillis += 50; // < 100ms
    TEST_ASSERT_FALSE(knobs.setValue(0, 1234));
    TEST_ASSERT_EQUAL_INT(afterTurn, knobs.getValue(0));

    fakeMillis += 60; // >= 100ms
    TEST_ASSERT_TRUE(knobs.setValue(0, 1234));
    TEST_ASSERT_EQUAL_INT(1234, knobs.getValue(0));
}

void test_knobs_discards_first_crosstalk_read_after_mux_switch() {
    knobs.setActive(true);
    // Inject a huge stale crosstalk value as the very first read on knob 0 after mux switch,
    // followed by the true resting values (2048, 4095)
    muxA.sequence[testKmap[0]] = {0, 2048};
    muxB.sequence[testKmap[0]] = {0, 4095};

    fakeMillis += 20;
    knobs.tick();

    TEST_ASSERT_GREATER_OR_EQUAL_UINT(15, lastDelayUs);
    TEST_ASSERT_EQUAL_INT(0, valCbCount);
    TEST_ASSERT_EQUAL_INT(0, knobs.getValue(0));
}

void test_knobs_oversampling_rejects_outlier_spikes() {
    knobs.setActive(true);
    // 1 dummy read + 18 samples on knob 0 containing both a rail-high (4095)
    // and rail-low (0) single-sample spike amidst steady resting values (2048).
    muxA.sequence[testKmap[0]] = {
        0, // dummy
        2048, 2048, 4095, 2048, 2048, 2048, 0, 2048, 2048,
        2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048
    };
    muxB.sequence[testKmap[0]] = {
        0, // dummy
        4095, 0, 4095, 4095, 4095, 4095, 4095, 4095, 4095,
        4095, 4095, 4095, 4095, 4095, 4095, 4095, 4095, 4095
    };

    fakeMillis += 20;
    knobs.tick();

    TEST_ASSERT_EQUAL_INT(0, valCbCount);
    TEST_ASSERT_EQUAL_INT(0, knobs.getValue(0));
}

void test_knobs_7bit_fractional_step_accumulation() {
    // Configure 7-bit range [0..127] where small turns produce 0.5..0.9 steps/tick
    knobs.setLimits(0, 127);
    knobs.setValue(0);
    knobs.setActive(true);

    // Slowly rotate CW in tiny ~2° increments (2°/360° * 128 = 0.71 steps < 1.0)
    // Without fractional accumulation, every tick would truncate to 0!
    const float twoPi = 2.0f * (float)M_PI;
    for (int step = 1; step <= 20; step++) {
        // start from angle = +pi/2 (va=0, vb=1) and move CW (decreasing angle)
        float a = (float)M_PI / 2.0f - (twoPi * (step * 2.0f)) / 360.0f;
        muxA.values[testKmap[0]] = 2048 + (int)(2047.0f * cosf(a));
        muxB.values[testKmap[0]] = 2048 + (int)(2047.0f * sinf(a));
        fakeMillis += 20;
        knobs.tick();
    }
    // 40° / 360° * 128 ≈ 14 steps (allow slight MAvg lag)
    TEST_ASSERT_GREATER_THAN_INT(8, knobs.getValue(0));
}

// --- UI regression tests ---

void test_ui_setinfo_splits_without_duplicating_boundary_char() {
    // With 6 px/char mock font, 21 chars = 126 px (<128) fit on display 1,
    // and char 22 ('V') must start display 2 WITHOUT appearing on display 1.
    const char *msg = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    ui.setInfo(msg, static_cast<unsigned>(std::strlen(msg)));

    // Last drawStr on each display is the center info line (x=0, y=35)
    std::string leftInfo, rightInfo;
    for (const auto &s : oledLeft.strings) {
        if (s.x == 0 && s.y == 35) leftInfo = s.text;
    }
    for (const auto &s : oledRight.strings) {
        if (s.x == 0 && s.y == 35) rightInfo = s.text;
    }
    TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOPQRSTU", leftInfo.c_str());
    TEST_ASSERT_EQUAL_STRING("VWXYZ", rightInfo.c_str());
    TEST_ASSERT_EQUAL_STRING(msg, (leftInfo + rightInfo).c_str());
}

void test_ui_standalone_percentage_midicc_labels_and_clamping() {
    // Standalone mode should show MidiCC labels and percentage values
    ui.setValue(0, VAL_MAX + 9999); // must clamp to VAL_MAX (100.0%, bar width 63)

    bool foundLabel = false, foundPct = false;
    for (const auto &s : oledLeft.strings) {
        if (s.text == "MidiCC 9,41") foundLabel = true;
        if (s.text == "100.0%") foundPct = true;
    }
    TEST_ASSERT_TRUE(foundLabel);
    TEST_ASSERT_TRUE(foundPct);
    TEST_ASSERT_FALSE(oledLeft.boxes.empty());
    TEST_ASSERT_EQUAL_UINT(63, oledLeft.boxes[0].w);
}

void test_ui_automation_indicator_stays_inside_frame() {
    // Param 3 is drawn in column 2 (x = 65) on oledRight (width 128 -> max x = 127)
    ui.setFlags(3, 0x01);
    TEST_ASSERT_FALSE(oledRight.triangles.empty());
    for (const auto &t : oledRight.triangles) {
        TEST_ASSERT_LESS_OR_EQUAL_UINT(127, t.x1);
        TEST_ASSERT_LESS_OR_EQUAL_UINT(127, t.x2);
    }
    for (const auto &l : oledRight.lines) {
        TEST_ASSERT_LESS_OR_EQUAL_UINT(127, l.x1);
    }
}

// --- Leds regression tests ---

void test_leds_clamp_flashed_lightness_to_unit() {
    knobs.getClipped()[0] = true;
    knobs.getClipped()[7] = true;
    leds.setBrightness(0.8f); // 0.8 * 2.5 = 2.0 -> must clamp to 1.0!
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, strip1.pixels[0].L);
    // strip2 pixel 0 corresponds to flash[(numParams-1)-0] = flash[7]
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, strip2.pixels[0].L);
}

void test_leds_skip_redundant_show_when_unchanged() {
    leds.setColors();
    TEST_ASSERT_EQUAL_UINT(1, strip1.showCount);
    TEST_ASSERT_EQUAL_UINT(1, strip2.showCount);

    // Repeated calls with identical state must not re-transmit WS2812 frames
    leds.setColors();
    leds.setBrightness(0.05f);
    leds.setPattern(0);
    TEST_ASSERT_EQUAL_UINT(1, strip1.showCount);
    TEST_ASSERT_EQUAL_UINT(1, strip2.showCount);

    // Flash state change must transmit once, then stay quiet
    knobs.getClipped()[0] = true;
    leds.setColors();
    TEST_ASSERT_EQUAL_UINT(2, strip1.showCount);
    TEST_ASSERT_EQUAL_UINT(2, strip2.showCount);

    leds.setColors();
    TEST_ASSERT_EQUAL_UINT(2, strip1.showCount);

    // Clearing flash or changing pattern must transmit again
    knobs.getClipped()[0] = false;
    leds.setColors();
    TEST_ASSERT_EQUAL_UINT(3, strip1.showCount);

    leds.setPattern(1);
    TEST_ASSERT_EQUAL_UINT(4, strip1.showCount);
}

// --- MidiIO regression tests ---

void test_midi_14bit_cc_reassembly_masks_lsb_without_overflow() {
    using MI = MIDI_NAMESPACE::MidiInterface<MIDI_NAMESPACE::SerialMIDI<Adafruit_USBD_MIDI>>;
    TEST_ASSERT_NOT_NULL(MI::lastCCCB);

    // Send MSB=64 (8192), then LSB=10 -> 8202
    MI::lastCCCB(1, CC_MSB_ValueBase + 0, 64);
    MI::lastCCCB(1, CC_LSB_ValueBase + 0, 10);
    TEST_ASSERT_EQUAL_INT((64 << 7) | 10, knobs.getValue(0));

    // Send another LSB=25 without MSB -> must REPLACE LSB (8217), NOT add (8227)!
    MI::lastCCCB(1, CC_LSB_ValueBase + 0, 25);
    TEST_ASSERT_EQUAL_INT((64 << 7) | 25, knobs.getValue(0));
}

void test_midi_sysex_rejects_truncated_string_payload() {
    using MI = MIDI_NAMESPACE::MidiInterface<MIDI_NAMESPACE::SerialMIDI<Adafruit_USBD_MIDI>>;
    TEST_ASSERT_NOT_NULL(MI::lastSysExCB);

    ui.enableExtInfo(true);
    // First set a valid name on param 0: "Cut" (len=3)
    byte validName[] = {0xF0, 0x7D, 0x00, 0x00, 0x03, 'C', 'u', 't', 0xF7};
    MI::lastSysExCB(validName, sizeof(validName));

    // Now send a malformed SysEx claiming len=10 with only 2 data bytes
    byte badName[] = {0xF0, 0x7D, 0x00, 0x00, 0x0A, 'B', 'a', 0xF7};
    unsigned prevUpdates = oledLeft.updateCount;
    MI::lastSysExCB(badName, sizeof(badName));

    // Must be rejected without redrawing or overwriting "Cut"
    TEST_ASSERT_EQUAL_UINT(prevUpdates, oledLeft.updateCount);
    bool stillCut = false;
    for (const auto &s : oledLeft.strings) {
        if (s.text == "Cut") stillCut = true;
    }
    TEST_ASSERT_TRUE(stillCut);
}

void test_midi_identity_request_replies_with_hw_and_fw_version() {
    using MI = MIDI_NAMESPACE::MidiInterface<MIDI_NAMESPACE::SerialMIDI<Adafruit_USBD_MIDI>>;
    MI::resetCaptures();

    byte req[] = {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7};
    MI::lastSysExCB(req, sizeof(req));

    TEST_ASSERT_EQUAL_UINT(1, MI::sentSysEx.size());
    const auto &reply = MI::sentSysEx[0];
    const byte expected[] = {
        0xF0, 0x7E, 0x00, 0x06, 0x02, 0x7D, 0x01, 0x00,
        HW_VER & 0x7F, 0x00,
        FW_VER_MAJOR & 0x7F, FW_VER_MINOR & 0x7F, FW_VER_PATCH & 0x7F, 0x00,
        0xF7
    };
    TEST_ASSERT_EQUAL_UINT(sizeof(expected), reply.size());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, reply.data(), sizeof(expected));
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_debug_printf_truncates_without_overread);
    RUN_TEST(test_knobs_begin_has_no_startup_transient_or_callbacks);
    RUN_TEST(test_knobs_inactive_tracks_shaft_without_mutating_values);
    RUN_TEST(test_knobs_active_low_button_polarity);
    RUN_TEST(test_knobs_setvalue_bounds_clamping_and_guard);
    RUN_TEST(test_knobs_discards_first_crosstalk_read_after_mux_switch);
    RUN_TEST(test_knobs_oversampling_rejects_outlier_spikes);
    RUN_TEST(test_knobs_7bit_fractional_step_accumulation);
    RUN_TEST(test_ui_setinfo_splits_without_duplicating_boundary_char);
    RUN_TEST(test_ui_standalone_percentage_midicc_labels_and_clamping);
    RUN_TEST(test_ui_automation_indicator_stays_inside_frame);
    RUN_TEST(test_leds_clamp_flashed_lightness_to_unit);
    RUN_TEST(test_leds_skip_redundant_show_when_unchanged);
    RUN_TEST(test_midi_14bit_cc_reassembly_masks_lsb_without_overflow);
    RUN_TEST(test_midi_sysex_rejects_truncated_string_payload);
    RUN_TEST(test_midi_identity_request_replies_with_hw_and_fw_version);
    UNITY_END();
}
