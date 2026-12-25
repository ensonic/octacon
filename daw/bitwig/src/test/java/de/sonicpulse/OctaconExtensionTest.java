package de.sonicpulse;

import static org.junit.jupiter.api.Assertions.*;

import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import com.bitwig.extension.api.util.midi.ShortMidiMessage;

class OctaconExtensionTest {
    private FakeBitwigHost fake;
    private OctaconExtension ext;

    @BeforeEach
    void setUp() {
        fake = new FakeBitwigHost();
        ext = new OctaconExtension(new OctaconExtensionDefinition(), fake.host);
    }

    @Test
    void initSendsHelloAndMidiIdentityRequestAndDisablesInfoSetting() {
        ext.init();

        assertEquals("Not detected", fake.deviceInfoValue);
        assertTrue(fake.deviceInfoDisabled, "Device Info setting should be read-only");
        assertTrue(fake.sentSysex.contains(OctaconExtension.SYSEX_HELLO));
        assertTrue(fake.sentSysex.contains(OctaconExtension.SYSEX_IDENTITY_REQ));
    }

    @Test
    void identityReplyParsesHwAndFwVersionAndUpdatesSetting() {
        ext.init();
        // HW v2, FW v0.2.0
        fake.receiveSysex("f07e0006027d0100020000020000f7");

        assertEquals(2, ext.getHardwareVersion());
        assertTrue(ext.isFirmwareAtLeast(0, 2, 0));
        assertTrue(ext.isFirmwareAtLeast(0, 1, 9));
        assertFalse(ext.isFirmwareAtLeast(0, 2, 1));
        assertFalse(ext.isFirmwareAtLeast(1, 0, 0));
        assertEquals("HW v2, FW v0.2.0", fake.deviceInfoValue);
    }

    @Test
    void ignoresMalformedOrUnrelatedSysex() {
        ext.init();
        assertDoesNotThrow(() -> fake.receiveSysex(null));
        assertDoesNotThrow(() -> fake.receiveSysex("f07e000602f7"));
        assertDoesNotThrow(() -> fake.receiveSysex("f0010203f7"));
        assertEquals("Not detected", fake.deviceInfoValue);
        assertEquals(0, ext.getHardwareVersion());
    }

    @Test
    void queuedMidiAndSysexRequestFlushAndDrainCleanly() {
        ext.init();
        ext.flush();
        fake.clearSent();

        ext.sendMidiCC(
            new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, 9, 64),
            new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, 41, 12));
        ext.sendMidiSysEx("03 01");

        assertEquals(2, fake.flushRequests);
        ext.flush();
        assertEquals(2, fake.sentMidi.size());
        assertEquals(1, fake.sentSysex.size());
        assertEquals("F0 7D 03 01 F7", fake.sentSysex.get(0));

        // Second flush on empty queues is a clean no-op
        fake.clearSent();
        ext.flush();
        assertTrue(fake.sentMidi.isEmpty());
        assertTrue(fake.sentSysex.isEmpty());
    }

    @Test
    void toHexStringMasksTo7BitWithNoTrailingSpaces() {
        assertEquals("41 42 43", ext.toHexString("ABC"));
        assertEquals("", ext.toHexString(""));
    }

    @Test
    void exitSendsByeAndStopsReschedulingTimer() {
        ext.init();
        assertEquals(1, fake.scheduledTasks.size());
        Runnable task = fake.scheduledTasks.get(0);

        fake.scheduledTasks.clear();
        ext.exit();
        assertTrue(fake.sentSysex.contains(OctaconExtension.SYSEX_BYE));

        // Running the already-scheduled task after exit must NOT reschedule it
        task.run();
        assertTrue(fake.scheduledTasks.isEmpty());
    }
}
