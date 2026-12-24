package de.sonicpulse;

import com.bitwig.extension.controller.api.ControllerHost;
import com.bitwig.extension.controller.api.MidiIn;
import com.bitwig.extension.controller.api.MidiOut;
import com.bitwig.extension.controller.api.Preferences;
import com.bitwig.extension.controller.api.SettableStringValue;
import com.bitwig.extension.controller.api.Setting;

import java.util.ArrayDeque;

import com.bitwig.extension.api.util.midi.ShortMidiMessage;
import com.bitwig.extension.callback.ShortMidiMessageReceivedCallback;
import com.bitwig.extension.controller.ControllerExtension;

/*
 * build & install
 *   cd daw/bitwig
 *   mvn install
 *   cp target/Octacon.bwextension ~/Bitwig\ Studio/Extensions/
 */
public class OctaconExtension extends ControllerExtension {
    static final String SYSEX_BEGIN = "F0 7D ";
    static final String SYSEX_END = " F7";
    // Daw-Mode (on/off)
    static final String SYSEX_HELLO = SYSEX_BEGIN + "02 01" + SYSEX_END;
    static final String SYSEX_BYE = SYSEX_BEGIN + "02 00" + SYSEX_END;
    // Standard MIDI Universal Non-Real-Time Identity Request
    static final String SYSEX_IDENTITY_REQ = "F0 7E 7F 06 01 F7";
    static final int SYSEX_RATE = 100;

    private Mode[] modes = new Mode[2];
    private int mode = 0;
    private boolean running = false;

    private int hwVersion = 0;
    private int fwMajor = 0;
    private int fwMinor = 0;
    private int fwPatch = 0;
    private SettableStringValue deviceInfoSetting;

    private ControllerHost host;
    private MidiOut outPort;

    private ArrayDeque<ShortMidiMessage> midiCC = new ArrayDeque<ShortMidiMessage>();
    private ArrayDeque<String> midiSysEx = new ArrayDeque<String>();

    private Runnable queueDisplayValueChanges = new QueueDisplayValueChanges();

    protected OctaconExtension(final OctaconExtensionDefinition definition, final ControllerHost host) {
        super(definition, host);
    }

    @Override
    public void init() {
        host = getHost();
        Logger.init(host);

        Preferences prefs = host.getPreferences();
        deviceInfoSetting = prefs.getStringSetting("Device", "Info", 24, "Not detected");
        deviceInfoSetting.set("Not detected");
        if (deviceInfoSetting instanceof Setting) {
            ((Setting) deviceInfoSetting).disable();
        }

        modes[0] = new CtrlMode(this, host);
        modes[1] = new NavMode(this, host);

        // start receiving data before sending initial queries
        MidiIn inPort = host.getMidiInPort(0);
        inPort.setMidiCallback((ShortMidiMessageReceivedCallback) msg -> onMidi0(msg));
        inPort.setSysexCallback(data -> onSysex0(data));

        outPort = host.getMidiOutPort(0);
        outPort.sendSysex(SYSEX_HELLO);
        outPort.sendSysex(SYSEX_IDENTITY_REQ);

        // rate limit sending the pretty values, when using automation this can
        // otherwise overload the controller
        running = true;
        host.scheduleTask(queueDisplayValueChanges, SYSEX_RATE);
        modes[mode].activate();

        Logger.log("Octacon initialized");
    }

    @Override
    public void exit() {
        running = false;
        outPort.sendSysex(SYSEX_BYE);
    }

    @Override
    public void flush() {
        while (!midiCC.isEmpty()) {
            ShortMidiMessage m = midiCC.remove();
            outPort.sendMidi(m.getStatusByte(), m.getData1(), m.getData2());
        }
        while (!midiSysEx.isEmpty()) {
            String m = midiSysEx.remove();
            outPort.sendSysex(SYSEX_BEGIN + m + SYSEX_END);
        }
    }

    public void changeMode() {
        modes[mode].deactivate();
        mode = 1 - mode;
        modes[mode].activate();
    }

    public void sendMidiCC(ShortMidiMessage m1, ShortMidiMessage m2) {
        midiCC.add(m1);
        midiCC.add(m2);
        if (host != null) {
            host.requestFlush();
        }
    }

    public void sendMidiSysEx(String data) {
        midiSysEx.add(data);
        if (host != null) {
            host.requestFlush();
        }
    }

    public String toHexString(String s) {
        StringBuilder sb = new StringBuilder(s.length() * 3);
        for (int i = 0; i < s.length(); i++) {
            if (i > 0) {
                sb.append(' ');
            }
            sb.append(String.format("%02x", s.charAt(i) & 0x7F));
        }
        return sb.toString();
    }

    public int getHardwareVersion() {
        return hwVersion;
    }

    public boolean isFirmwareAtLeast(int major, int minor, int patch) {
        if (fwMajor != major) return fwMajor > major;
        if (fwMinor != minor) return fwMinor > minor;
        return fwPatch >= patch;
    }

    private void onMidi0(ShortMidiMessage msg) {
        if (!msg.isControlChange()) {
            return;
        }
        modes[mode].onMidi0(msg);
    }

    private void onSysex0(String data) {
        if (data == null) {
            return;
        }
        String hex = data.replaceAll("\\s+", "").toLowerCase();
        // Standard MIDI Identity Reply:
        // F0 7E <dev> 06 02 7D 01 00 <hw_lo> <hw_hi> <fw_maj> <fw_min> <fw_pat> <extra> F7
        if (hex.length() == 30 && hex.startsWith("f07e") && hex.endsWith("f7")
                && hex.substring(6, 16).equals("06027d0100")) {
            int hwLo = Integer.parseInt(hex.substring(16, 18), 16);
            int hwHi = Integer.parseInt(hex.substring(18, 20), 16);
            hwVersion = hwLo | (hwHi << 7);
            fwMajor = Integer.parseInt(hex.substring(20, 22), 16);
            fwMinor = Integer.parseInt(hex.substring(22, 24), 16);
            fwPatch = Integer.parseInt(hex.substring(24, 26), 16);
            String info = String.format("HW v%d, FW v%d.%d.%d", hwVersion, fwMajor, fwMinor, fwPatch);
            deviceInfoSetting.set(info);
            Logger.log("Octacon detected: %s", info);
        }
    }

    private class QueueDisplayValueChanges implements Runnable {
        @Override
        public void run() {
            if (!running) {
                return;
            }
            modes[mode].handlePrettyValues();
            host.scheduleTask(queueDisplayValueChanges, SYSEX_RATE);
        }
    }
}
