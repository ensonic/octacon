package de.sonicpulse;

import static org.junit.jupiter.api.Assertions.*;

import java.util.ArrayList;
import java.util.List;

import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import com.bitwig.extension.api.util.midi.ShortMidiMessage;

class ModeTest {
    private FakeBitwigHost fake;
    private OctaconExtension ext;
    private TestMode mode;

    private static class TestMode extends Mode {
        final List<int[]> handledValues = new ArrayList<>();
        int infoUpdates = 0;

        TestMode(OctaconExtension ext) {
            super(ext);
        }

        @Override
        public void handleValue(int ix, int data1, int data2) {
            handledValues.add(new int[] { ix, values[ix] });
        }

        @Override
        public void updateInfoString() {
            infoUpdates++;
        }
    }

    @BeforeEach
    void setUp() {
        fake = new FakeBitwigHost();
        ext = new OctaconExtension(new OctaconExtensionDefinition(), fake.host);
        ext.init();
        ext.flush();
        fake.clearSent();

        mode = new TestMode(ext);
        mode.activate();
        ext.flush();
        fake.clearSent();
    }

    private static void assertValid7BitSysEx(String sysex) {
        String[] bytes = sysex.trim().split("\\s+");
        assertEquals("F0", bytes[0]);
        assertEquals("F7", bytes[bytes.length - 1]);
        for (int i = 1; i < bytes.length - 1; i++) {
            assertEquals(2, bytes[i].length(), "Byte must be 2 hex digits: " + bytes[i]);
            int val = Integer.parseInt(bytes[i], 16);
            assertTrue(val >= 0 && val <= 0x7F, "SysEx data byte must be 7-bit: " + bytes[i]);
        }
    }

    @Test
    void sysexStringLengthMatchesSanitizedNonAsciiAndTrimmedPayload() {
        mode.names[0] = "  -∞ dB °µ  ";
        mode.sendParamName(0);
        ext.flush();

        assertEquals(1, fake.sentSysex.size());
        String msg = fake.sentSysex.get(0);
        assertValid7BitSysEx(msg);

        // Cleaned printable ASCII: "- dB" -> 4 bytes: 2d 20 64 42
        String[] bytes = msg.trim().split("\\s+");
        int declaredLen = Integer.parseInt(bytes[4], 16);
        int payloadBytes = bytes.length - 6; // F0 7D 00 <ix> <len> ... F7
        assertEquals(4, declaredLen);
        assertEquals(declaredLen, payloadBytes);
    }

    @Test
    void sysexStringTruncatesLongStringsToMaxSysExStrLen() {
        String huge = "A".repeat(200);
        mode.sendInfoString(huge);
        ext.flush();

        assertEquals(1, fake.sentSysex.size());
        String msg = fake.sentSysex.get(0);
        assertValid7BitSysEx(msg);

        String[] bytes = msg.trim().split("\\s+");
        int declaredLen = Integer.parseInt(bytes[3], 16);
        int payloadBytes = bytes.length - 5; // F0 7D 04 <len> ... F7
        assertEquals(Mode.MaxSysExStrLen, declaredLen);
        assertEquals(declaredLen, payloadBytes);
    }

    @Test
    void sysexEmptyStringHasZeroLengthAndNoTrailingJunk() {
        mode.sendInfoString("");
        ext.flush();

        assertEquals(1, fake.sentSysex.size());
        assertEquals("F0 7D 04 00 F7", fake.sentSysex.get(0));
    }

    @Test
    void sendParamTicksClampsOutOfRangeToZero() {
        mode.ticks[0] = 128; // >= 0x80 would corrupt SysEx!
        mode.ticks[1] = 300; // > 0xFF would emit 3 hex digits!
        mode.ticks[2] = 12;  // valid (<= 63)
        mode.ticks[3] = -5;

        mode.sendParamTicks(0);
        mode.sendParamTicks(1);
        mode.sendParamTicks(2);
        mode.sendParamTicks(3);
        ext.flush();

        assertEquals(4, fake.sentSysex.size());
        assertEquals("F0 7D 05 00 00 F7", fake.sentSysex.get(0));
        assertEquals("F0 7D 05 01 00 F7", fake.sentSysex.get(1));
        assertEquals("F0 7D 05 02 0c F7", fake.sentSysex.get(2));
        assertEquals("F0 7D 05 03 00 F7", fake.sentSysex.get(3));
        fake.sentSysex.forEach(ModeTest::assertValid7BitSysEx);
    }

    @Test
    void handlePrettyValuesDeduplicatesByContentNotReference() {
        mode.displayValues[0][0] = new String("0.0 dB");
        mode.handlePrettyValues();
        ext.flush();
        assertEquals(1, fake.sentSysex.size());

        fake.clearSent();
        // Distinct String instance with identical text must NOT resend SysEx
        mode.displayValues[0][0] = new String("0.0 dB");
        mode.handlePrettyValues();
        ext.flush();
        assertEquals(0, fake.sentSysex.size());
    }

    @Test
    void fourteenBitCCLatchesMsbAndFiresHandleValueOnceOnLsb() {
        // Send MSB=64 -> must NOT call handleValue yet
        mode.onMidi0(new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, Mode.CC_MSB_ValueBase + 1, 64));
        assertTrue(mode.handledValues.isEmpty());

        // Send LSB=12 -> combines (64 << 7) | 12 = 8204 and calls handleValue once
        mode.onMidi0(new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, Mode.CC_LSB_ValueBase + 1, 12));
        assertEquals(1, mode.handledValues.size());
        assertEquals(1, mode.handledValues.get(0)[0]);
        assertEquals((64 << 7) | 12, mode.handledValues.get(0)[1]);

        // Another LSB=50 without MSB -> replaces LSB cleanly (8242), never accumulates!
        mode.onMidi0(new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, Mode.CC_LSB_ValueBase + 1, 50));
        assertEquals(2, mode.handledValues.size());
        assertEquals((64 << 7) | 50, mode.handledValues.get(1)[1]);
    }

    @Test
    void activateImmediatelyQueuesDisplayValues() {
        mode.deactivate();
        mode.displayValues[0][0] = "50%";
        fake.clearSent();

        mode.activate();
        ext.flush();

        boolean sawPrettyValue = fake.sentSysex.stream()
            .anyMatch(s -> s.startsWith("F0 7D 01 00 03 "));
        assertTrue(sawPrettyValue, "activate() must immediately queue pretty display values");
    }
}
