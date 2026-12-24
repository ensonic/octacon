package de.sonicpulse;

import java.util.Objects;

import com.bitwig.extension.api.util.midi.ShortMidiMessage;

public class Mode {
    static final int NumControls = 8;
    static final int CC_MSB_ValueBase = 9;
    static final int CC_LSB_ValueBase = 9 + 32;
    static final int CC_ButtonBase = 9 + 8;
    // flag constants
    static final int Flag_HasAutomation = 1 << 0;
    // keep SysEx payloads well below Arduino MIDI Library's 128-byte buffer
    static final int MaxSysExStrLen = 100;
    static final int MaxDisplayTicks = 63;

    protected int ledPattern = 0;
    protected int[] msbValues = new int[NumControls];
    protected int[] values = new int[NumControls];
    protected int[] ticks = new int[NumControls];
    protected int[] flags = new int[NumControls]; // could use java.util.BitSet, but seems overkill
    protected String[][] displayValues = new String[NumControls][2];
    protected String[] names = new String[NumControls];
    protected boolean active;
    protected OctaconExtension ext;

    public Mode(OctaconExtension ext) {
        this.ext = ext;
        for (int i = 0; i < NumControls; i++) {
            msbValues[i] = 0;
            values[i] = 0;
            ticks[i] = 0;
            flags[i] = 0;
            displayValues[i][0] = "";
            displayValues[i][1] = "";
            names[i] = "";
        }
    }

    public void activate() {
        active = true;
        sendLedPattern();
        for (int i = 0; i < NumControls; i++) {
            sendParamValue(i);
            sendParamDisplayValue(i);
            sendParamName(i); 
            sendParamTicks(i);
            sendParamFlags(i);
        }
        handlePrettyValues();
        updateInfoString();
    }

    public void deactivate() {
        active = false;
    }

    public void onMidi0(ShortMidiMessage msg) {
        if (!active) return;
        int data1 = msg.getData1();
        int data2 = msg.getData2() & 0x7F;
        if (data1 >= CC_MSB_ValueBase && data1 < CC_MSB_ValueBase + NumControls) {
            int ix = data1 - CC_MSB_ValueBase;
            msbValues[ix] = data2;
        } else if (data1 >= CC_LSB_ValueBase && data1 < CC_LSB_ValueBase + NumControls) {
            int ix = data1 - CC_LSB_ValueBase;
            values[ix] = (msbValues[ix] << 7) | data2;
            handleValue(ix, data1, data2);
        } else if (data1 >= CC_ButtonBase && data1 < CC_ButtonBase + NumControls) {
            int ix = data1 - CC_ButtonBase;
            handleButton(ix, data1, data2);
        }
    }

    public void handleValue(int ix, int data1, int data2) {
    }

    public void handleButton(int ix, int data1, int data2) {
        // Logger.log("base.button[%d]=%d", ix, data2);
        if (data2 > 0) {
            ext.changeMode();
        }
    }

    public void updateInfoString() {
    }

    public void handlePrettyValues() {
        if (!active) return;
        for (int ix = 0; ix < NumControls; ix++) {
            String[] dv = displayValues[ix];
            if (Objects.equals(dv[0], dv[1])) {
                continue;
            }
            dv[1] = dv[0];
            sendSysExString(String.format("01 %02x", ix), dv[1]);
        }
    }

    private static String sanitizeSysExString(String s) {
        if (s == null) {
            return "";
        }
        // keep printable 7-bit ASCII only (0x20..0x7E)
        String clean = s.replaceAll("[^\\x20-\\x7E]", "").trim();
        if (clean.length() > MaxSysExStrLen) {
            clean = clean.substring(0, MaxSysExStrLen);
        }
        return clean;
    }

    private void sendSysExString(String prefix, String value) {
        String clean = sanitizeSysExString(value);
        if (clean.isEmpty()) {
            ext.sendMidiSysEx(String.format("%s 00", prefix));
        } else {
            ext.sendMidiSysEx(String.format("%s %02x %s", prefix, clean.length(), ext.toHexString(clean)));
        }
    }

    protected void sendParamValue(int ix) {
        msbValues[ix] = values[ix] >> 7;
        if (!active) return;
        ext.sendMidiCC(
            new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, CC_MSB_ValueBase + ix, values[ix] >> 7),
            new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, CC_LSB_ValueBase + ix, values[ix] & 127));
    }

    protected void sendParamName(int ix) {
        if (!active) return;
        sendSysExString(String.format("00 %02x", ix), names[ix]);
    }

    protected void sendParamDisplayValue(int ix) {
        // this will trigger the change detection in the deferred sending
        // we need to use a string that we would otherwise not have
        displayValues[ix][1] = "\n";
    }

    protected void sendParamTicks(int ix) {
        if (!active) return;
        int t = ticks[ix];
        // SysEx bytes must be 7-bit, and the 63px OLED bar only draws ticks <= 63
        if (t < 0 || t > MaxDisplayTicks) {
            t = 0;
        }
        ext.sendMidiSysEx(String.format("05 %02x %02x", ix, t));
    }

    protected void sendParamFlags(int ix) {
        if (!active) return;
        ext.sendMidiSysEx(String.format("06 %02x %02x", ix, flags[ix] & 0x7F));
    }

    protected void sendLedPattern() {
        // toggle led-color on device
        ext.sendMidiSysEx(String.format("03 %02x", ledPattern & 0x7F));
    }

    protected void sendInfoString(String value) {
        if (!active) return;
        sendSysExString("04", value);
    }
}
