package de.sonicpulse;

import static org.junit.jupiter.api.Assertions.*;

import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

class NavModeTest {
    private FakeBitwigHost fake;
    private OctaconExtension ext;

    @BeforeEach
    void setUp() {
        fake = new FakeBitwigHost();
        ext = new OctaconExtension(new OctaconExtensionDefinition(), fake.host);
        ext.init();
        ext.changeMode(); // switch to NavMode
        ext.flush();
        fake.clearSent();
    }

    private void send14BitCC(int knobIx, int value14) {
        fake.receiveCC(Mode.CC_MSB_ValueBase + knobIx, (value14 >> 7) & 0x7F);
        fake.receiveCC(Mode.CC_LSB_ValueBase + knobIx, value14 & 0x7F);
    }

    @Test
    void handlesEmptyOrUninitializedBanksAndPagesWithoutThrowing() {
        // pageNames is null, trackSize == 0, deviceSize == 0
        assertDoesNotThrow(() -> send14BitCC(0, 8192)); // Track
        assertDoesNotThrow(() -> send14BitCC(4, 8192)); // Device
        assertDoesNotThrow(() -> send14BitCC(7, 8192)); // Page
        assertEquals(-1, fake.selectedTrackIx);
        assertEquals(-1, fake.selectedDeviceIx);
        assertEquals(-1, fake.selectedPageSet);
    }

    @Test
    void clampsOversizedTrackAndDeviceCountsToBankSize() {
        fake.trackCountObs.forEach(cb -> cb.valueChanged(150));  // > maxTracksPerBank (100)
        fake.deviceCountObs.forEach(cb -> cb.valueChanged(150)); // > maxDevicesPerBank (100)

        assertDoesNotThrow(() -> send14BitCC(0, 16383));
        assertDoesNotThrow(() -> send14BitCC(4, 16383));
        assertEquals(99, fake.selectedTrackIx);
        assertEquals(99, fake.selectedDeviceIx);
    }

    @Test
    void directTrackSelectionJumpsMultipleTracksCleanly() {
        fake.trackCountObs.forEach(cb -> cb.valueChanged(8));
        fake.trackPosObs.forEach(cb -> cb.valueChanged(0));

        // Jump straight to track 5 (bin [10240..12287], center 11264)
        send14BitCC(0, 11264);
        assertEquals(5, fake.selectedTrackIx);
    }

    @Test
    void pageNamesBeforeSelectedPageIndexStillSyncsTicksAndCentersBins() {
        // pageNames arrives while pageIx == -1, then selectedPageIndex arrives
        fake.pageNamesObs.forEach(cb -> cb.valueChanged(new String[] { "P0", "P1", "P2", "P3" }));
        fake.clearSent();

        fake.pageIdxObs.forEach(cb -> cb.valueChanged(3));
        ext.flush();

        // Ticks for Page (knob 7) must be 4
        assertTrue(fake.sentSysex.contains("F0 7D 05 07 04 F7"),
            "Expected ticks=4 for Page knob, got: " + fake.sentSysex);

        // Centered bin for ix=3 of 4: (3.5 / 4.0) * 16384 = 14336 (MSB=112, LSB=0)
        boolean sawCenteredMsb = fake.sentMidi.stream()
            .anyMatch(m -> m[1] == Mode.CC_MSB_ValueBase + 7 && m[2] == (14336 >> 7));
        assertTrue(sawCenteredMsb, "Page index 3 of 4 should map to centered value 14336");
    }

    @Test
    void lastClickedParameterUses16384ResolutionAndObservesAutomation() {
        send14BitCC(3, 16383);
        assertEquals(16383, fake.lastClickedSetVal);
        assertEquals(16384, fake.lastClickedSetRes);

        fake.clearSent();
        fake.lastParamAutoObs.forEach(cb -> cb.valueChanged(true));
        ext.flush();
        assertTrue(fake.sentSysex.contains("F0 7D 06 03 01 F7"));
    }
}
