package de.sonicpulse;

import static org.junit.jupiter.api.Assertions.*;

import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

class CtrlModeTest {
    private FakeBitwigHost fake;
    private OctaconExtension ext;

    @BeforeEach
    void setUp() {
        fake = new FakeBitwigHost();
        ext = new OctaconExtension(new OctaconExtensionDefinition(), fake.host);
        ext.init();
        ext.flush();
        fake.clearSent();
    }

    @Test
    void handleValueUses16384ResolutionSoMaxReachesExactOne() {
        // Send max 14-bit value (16383 = MSB 127, LSB 127) on param 0
        fake.receiveCC(Mode.CC_MSB_ValueBase + 0, 127);
        fake.receiveCC(Mode.CC_LSB_ValueBase + 0, 127);

        assertEquals(16383, fake.lastSetParamVal[0]);
        assertEquals(16384, fake.lastSetParamRes[0]);
    }

    @Test
    void emptyPageNameDoesNotOverwritePageNamesWorkaround() {
        fake.trackNameObs.forEach(cb -> cb.valueChanged("Synth"));
        fake.deviceNameObs.forEach(cb -> cb.valueChanged("Polymer"));
        fake.pageNamesObs.forEach(cb -> cb.valueChanged(new String[] { "Osc", "Union" }));
        fake.pageIdxObs.forEach(cb -> cb.valueChanged(1));
        ext.flush();
        fake.clearSent();

        // Non-interned empty string from remoteControlCursor.getName() must be ignored
        fake.pageNameObs.forEach(cb -> cb.valueChanged(new String("")));
        ext.flush();
        assertTrue(fake.sentSysex.isEmpty(), "Empty page name should not overwrite Polymer/Union");
    }

    @Test
    void switchingToEmptyTrackClearsStaleDeviceAndPageNames() {
        fake.trackNameObs.forEach(cb -> cb.valueChanged("Track 1"));
        fake.deviceNameObs.forEach(cb -> cb.valueChanged("Polymer"));
        fake.pageNamesObs.forEach(cb -> cb.valueChanged(new String[] { "Osc" }));
        fake.pageIdxObs.forEach(cb -> cb.valueChanged(0));
        ext.flush();
        fake.clearSent();

        // Switch to empty Track 2 (no device, no pages)
        fake.trackNameObs.forEach(cb -> cb.valueChanged("Track 2"));
        fake.deviceNameObs.forEach(cb -> cb.valueChanged(""));
        fake.pageNamesObs.forEach(cb -> cb.valueChanged(new String[0]));
        fake.pageIdxObs.forEach(cb -> cb.valueChanged(-1));
        ext.flush();

        // Latest info SysEx (cmd 04) should be "Track 2//"
        String lastInfo = fake.sentSysex.stream()
            .filter(s -> s.startsWith("F0 7D 04 "))
            .reduce((a, b) -> b)
            .orElse("");
        String expected = "F0 7D 04 09 " + ext.toHexString("Track 2//") + " F7";
        assertEquals(expected, lastInfo);
    }

    @Test
    void parameterIndicationsToggleOnModeSwitch() {
        for (int i = 0; i < 8; i++) {
            assertTrue(fake.paramIndications[i], "CtrlMode active -> indications on");
        }

        // Switch to NavMode
        ext.changeMode();
        for (int i = 0; i < 8; i++) {
            assertFalse(fake.paramIndications[i], "NavMode active -> CtrlMode indications off");
        }

        // Switch back to CtrlMode
        ext.changeMode();
        for (int i = 0; i < 8; i++) {
            assertTrue(fake.paramIndications[i], "CtrlMode reactivated -> indications on");
        }
    }
}
