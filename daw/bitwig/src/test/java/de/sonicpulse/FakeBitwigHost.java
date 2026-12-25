package de.sonicpulse;

import java.lang.reflect.Proxy;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

import com.bitwig.extension.api.util.midi.ShortMidiMessage;
import com.bitwig.extension.callback.BooleanValueChangedCallback;
import com.bitwig.extension.callback.IntegerValueChangedCallback;
import com.bitwig.extension.callback.ShortMidiDataReceivedCallback;
import com.bitwig.extension.callback.ShortMidiMessageReceivedCallback;
import com.bitwig.extension.callback.ObjectValueChangedCallback;
import com.bitwig.extension.callback.StringValueChangedCallback;
import com.bitwig.extension.callback.SysexMidiDataReceivedCallback;
import com.bitwig.extension.controller.api.BooleanValue;
import com.bitwig.extension.controller.api.Channel;
import com.bitwig.extension.controller.api.ControllerHost;
import com.bitwig.extension.controller.api.PinnableCursorDevice;
import com.bitwig.extension.controller.api.CursorRemoteControlsPage;
import com.bitwig.extension.controller.api.CursorTrack;
import com.bitwig.extension.controller.api.Device;
import com.bitwig.extension.controller.api.DeviceBank;
import com.bitwig.extension.controller.api.DeviceChain;
import com.bitwig.extension.controller.api.IntegerValue;
import com.bitwig.extension.controller.api.LastClickedParameter;
import com.bitwig.extension.controller.api.MidiIn;
import com.bitwig.extension.controller.api.MidiOut;
import com.bitwig.extension.controller.api.Parameter;
import com.bitwig.extension.controller.api.Preferences;
import com.bitwig.extension.controller.api.RemoteControl;
import com.bitwig.extension.controller.api.SettableIntegerValue;
import com.bitwig.extension.controller.api.SettableRangedValue;
import com.bitwig.extension.controller.api.SettableStringValue;
import com.bitwig.extension.controller.api.Setting;
import com.bitwig.extension.controller.api.StringArrayValue;
import com.bitwig.extension.controller.api.StringValue;
import com.bitwig.extension.controller.api.Track;
import com.bitwig.extension.controller.api.TrackBank;

/**
 * Lightweight pure-Java fake of Bitwig's ControllerHost API for unit testing.
 */
class FakeBitwigHost {
    final List<int[]> sentMidi = new ArrayList<>();
    final List<String> sentSysex = new ArrayList<>();
    final List<Runnable> scheduledTasks = new ArrayList<>();
    int flushRequests = 0;

    ShortMidiDataReceivedCallback midiCallback;
    SysexMidiDataReceivedCallback sysexCallback;

    // Preferences string setting ("Device" / "Info")
    String deviceInfoValue;
    boolean deviceInfoDisabled = false;

    // Observable state shared by CtrlMode & NavMode cursors
    final List<StringValueChangedCallback> trackNameObs = new ArrayList<>();
    final List<IntegerValueChangedCallback> trackPosObs = new ArrayList<>();
    final List<IntegerValueChangedCallback> trackCountObs = new ArrayList<>();
    final List<StringValueChangedCallback> deviceNameObs = new ArrayList<>();
    final List<IntegerValueChangedCallback> devicePosObs = new ArrayList<>();
    final List<IntegerValueChangedCallback> deviceCountObs = new ArrayList<>();
    final List<StringValueChangedCallback> pageNameObs = new ArrayList<>();
    final List<ObjectValueChangedCallback<String[]>> pageNamesObs = new ArrayList<>();
    final List<IntegerValueChangedCallback> pageIdxObs = new ArrayList<>();

    // Remote control parameters (8)
    @SuppressWarnings("unchecked")
    final List<IntegerValueChangedCallback>[] paramValObs = new List[8];
    @SuppressWarnings("unchecked")
    final List<StringValueChangedCallback>[] paramNameObs = new List[8];
    @SuppressWarnings("unchecked")
    final List<StringValueChangedCallback>[] paramDispObs = new List[8];
    @SuppressWarnings("unchecked")
    final List<IntegerValueChangedCallback>[] paramTicksObs = new List[8];
    @SuppressWarnings("unchecked")
    final List<BooleanValueChangedCallback>[] paramAutoObs = new List[8];

    final boolean[] paramIndications = new boolean[8];
    final int[] lastSetParamVal = new int[8];
    final int[] lastSetParamRes = new int[8];

    // LastClickedParameter
    final List<IntegerValueChangedCallback> lastParamValObs = new ArrayList<>();
    final List<StringValueChangedCallback> lastParamNameObs = new ArrayList<>();
    final List<StringValueChangedCallback> lastParamDispObs = new ArrayList<>();
    final List<IntegerValueChangedCallback> lastParamTicksObs = new ArrayList<>();
    final List<BooleanValueChangedCallback> lastParamAutoObs = new ArrayList<>();
    int lastClickedSetVal = -1;
    int lastClickedSetRes = -1;

    // Navigation invocations
    int selectedTrackIx = -1;
    int selectedDeviceIx = -1;
    int selectedPageSet = -1;
    int trackBankSize = 0;
    int deviceBankSize = 0;

    final Map<Object, Integer> trackIndexByObj = new HashMap<>();
    final Map<Object, Integer> deviceIndexByObj = new HashMap<>();

    final ControllerHost host;

    FakeBitwigHost() {
        for (int i = 0; i < 8; i++) {
            paramValObs[i] = new ArrayList<>();
            paramNameObs[i] = new ArrayList<>();
            paramDispObs[i] = new ArrayList<>();
            paramTicksObs[i] = new ArrayList<>();
            paramAutoObs[i] = new ArrayList<>();
            lastSetParamVal[i] = -1;
            lastSetParamRes[i] = -1;
        }
        host = createHost();
    }

    private static <T> T proxy(Class<T> iface, java.lang.reflect.InvocationHandler h) {
        return iface.cast(Proxy.newProxyInstance(iface.getClassLoader(), new Class<?>[] { iface }, h));
    }

    private StringValue stringValue(List<StringValueChangedCallback> list) {
        return proxy(StringValue.class, (p, m, args) -> {
            if ("addValueObserver".equals(m.getName()) && args != null && args.length == 1) {
                list.add((StringValueChangedCallback) args[0]);
            }
            return null;
        });
    }

    private SettableStringValue settableStringValue(List<StringValueChangedCallback> list) {
        return proxy(SettableStringValue.class, (p, m, args) -> {
            if ("addValueObserver".equals(m.getName()) && args != null && args.length == 1) {
                list.add((StringValueChangedCallback) args[0]);
            }
            return null;
        });
    }

    private IntegerValue intValue(List<IntegerValueChangedCallback> list) {
        return proxy(IntegerValue.class, (p, m, args) -> {
            if ("addValueObserver".equals(m.getName()) && args != null && args.length == 1) {
                list.add((IntegerValueChangedCallback) args[0]);
            }
            return null;
        });
    }

    private BooleanValue boolValue(List<BooleanValueChangedCallback> list) {
        return proxy(BooleanValue.class, (p, m, args) -> {
            if ("addValueObserver".equals(m.getName()) && args != null && args.length == 1) {
                list.add((BooleanValueChangedCallback) args[0]);
            }
            return null;
        });
    }

    @SuppressWarnings("unchecked")
    private StringArrayValue stringArrayValue(List<ObjectValueChangedCallback<String[]>> list) {
        return proxy(StringArrayValue.class, (p, m, args) -> {
            if ("addValueObserver".equals(m.getName()) && args != null && args.length == 1) {
                list.add((ObjectValueChangedCallback<String[]>) args[0]);
            }
            return null;
        });
    }

    private SettableRangedValue rangedValue(List<IntegerValueChangedCallback> obs, int paramIx, boolean isLastClicked) {
        return proxy(SettableRangedValue.class, (p, m, args) -> {
            if ("addValueObserver".equals(m.getName()) && args != null && args.length == 2) {
                obs.add((IntegerValueChangedCallback) args[1]);
            } else if ("set".equals(m.getName()) && args != null && args.length == 2) {
                int v = ((Number) args[0]).intValue();
                int r = ((Number) args[1]).intValue();
                if (isLastClicked) {
                    lastClickedSetVal = v;
                    lastClickedSetRes = r;
                } else {
                    lastSetParamVal[paramIx] = v;
                    lastSetParamRes[paramIx] = r;
                }
            }
            return null;
        });
    }

    private RemoteControl remoteControl(int ix) {
        SettableRangedValue val = rangedValue(paramValObs[ix], ix, false);
        SettableStringValue name = settableStringValue(paramNameObs[ix]);
        StringValue disp = stringValue(paramDispObs[ix]);
        IntegerValue ticks = intValue(paramTicksObs[ix]);
        BooleanValue auto = boolValue(paramAutoObs[ix]);
        return proxy(RemoteControl.class, (p, m, args) -> {
            switch (m.getName()) {
                case "value": return val;
                case "name": return name;
                case "displayedValue": return disp;
                case "discreteValueCount": return ticks;
                case "hasAutomation": return auto;
                case "setIndication":
                    paramIndications[ix] = (Boolean) args[0];
                    return null;
                default: return null;
            }
        });
    }

    private LastClickedParameter lastClickedParameter() {
        SettableRangedValue val = rangedValue(lastParamValObs, -1, true);
        StringValue name = stringValue(lastParamNameObs);
        StringValue disp = stringValue(lastParamDispObs);
        IntegerValue ticks = intValue(lastParamTicksObs);
        BooleanValue auto = boolValue(lastParamAutoObs);
        Parameter param = proxy(Parameter.class, (p, m, args) -> {
            switch (m.getName()) {
                case "value": return val;
                case "name": return name;
                case "displayedValue": return disp;
                case "discreteValueCount": return ticks;
                case "hasAutomation": return auto;
                default: return null;
            }
        });
        return proxy(LastClickedParameter.class, (p, m, args) -> {
            if ("parameter".equals(m.getName())) return param;
            return null;
        });
    }

    private CursorRemoteControlsPage remoteControlsPage(int count) {
        RemoteControl[] params = new RemoteControl[count];
        for (int i = 0; i < count; i++) params[i] = remoteControl(i);
        StringValue pageName = stringValue(pageNameObs);
        StringArrayValue names = stringArrayValue(pageNamesObs);
        SettableIntegerValue selIdx = proxy(SettableIntegerValue.class, (p, m, args) -> {
            if ("addValueObserver".equals(m.getName()) && args != null && args.length == 1) {
                pageIdxObs.add((IntegerValueChangedCallback) args[0]);
            } else if ("set".equals(m.getName()) && args != null && args.length == 1) {
                selectedPageSet = (Integer) args[0];
            }
            return null;
        });
        return proxy(CursorRemoteControlsPage.class, (p, m, args) -> {
            switch (m.getName()) {
                case "getParameterCount": return count;
                case "getParameter": return params[(Integer) args[0]];
                case "getName": return pageName;
                case "pageNames": return names;
                case "selectedPageIndex": return selIdx;
                default: return null;
            }
        });
    }

    private DeviceBank deviceBank(int size) {
        deviceBankSize = size;
        Device[] devs = new Device[size];
        for (int i = 0; i < size; i++) {
            final int idx = i;
            devs[i] = proxy(Device.class, (p, m, args) -> {
                if ("equals".equals(m.getName())) return p == args[0];
                if ("hashCode".equals(m.getName())) return System.identityHashCode(p);
                return null;
            });
            deviceIndexByObj.put(devs[i], idx);
        }
        IntegerValue countVal = intValue(deviceCountObs);
        return proxy(DeviceBank.class, (p, m, args) -> {
            switch (m.getName()) {
                case "itemCount": return countVal;
                case "getDevice":
                    int idx = (Integer) args[0];
                    if (idx < 0 || idx >= size) throw new IndexOutOfBoundsException("device index " + idx);
                    return devs[idx];
                case "scrollIntoView": return null;
                default: return null;
            }
        });
    }

    private TrackBank trackBank(int size) {
        trackBankSize = size;
        Track[] tracks = new Track[size];
        for (int i = 0; i < size; i++) {
            final int idx = i;
            tracks[i] = proxy(Track.class, (p, m, args) -> {
                if ("equals".equals(m.getName())) return p == args[0];
                if ("hashCode".equals(m.getName())) return System.identityHashCode(p);
                return null;
            });
            trackIndexByObj.put(tracks[i], idx);
        }
        IntegerValue countVal = intValue(trackCountObs);
        return proxy(TrackBank.class, (p, m, args) -> {
            switch (m.getName()) {
                case "itemCount": return countVal;
                case "getItemAt":
                case "getTrack":
                    int idx = (Integer) args[0];
                    if (idx < 0 || idx >= size) throw new IndexOutOfBoundsException("track index " + idx);
                    return tracks[idx];
                case "scrollIntoView": return null;
                default: return null;
            }
        });
    }

    private PinnableCursorDevice cursorDevice() {
        SettableStringValue name = settableStringValue(deviceNameObs);
        IntegerValue pos = intValue(devicePosObs);
        DeviceChain chain = proxy(DeviceChain.class, (p, m, args) -> {
            if ("createDeviceBank".equals(m.getName())) return deviceBank((Integer) args[0]);
            return null;
        });
        return proxy(PinnableCursorDevice.class, (p, m, args) -> {
            switch (m.getName()) {
                case "name": return name;
                case "position": return pos;
                case "deviceChain": return chain;
                case "createCursorRemoteControlsPage": return remoteControlsPage((Integer) args[0]);
                case "selectDevice":
                    selectedDeviceIx = deviceIndexByObj.getOrDefault(args[0], -1);
                    return null;
                default: return null;
            }
        });
    }

    private CursorTrack cursorTrack() {
        SettableStringValue name = settableStringValue(trackNameObs);
        IntegerValue pos = intValue(trackPosObs);
        return proxy(CursorTrack.class, (p, m, args) -> {
            switch (m.getName()) {
                case "name": return name;
                case "position": return pos;
                case "createCursorDevice": return cursorDevice();
                case "selectChannel":
                    selectedTrackIx = trackIndexByObj.getOrDefault((Channel) args[0], -1);
                    return null;
                default: return null;
            }
        });
    }

    private Preferences preferences() {
        Object settingProxy = Proxy.newProxyInstance(
            SettableStringValue.class.getClassLoader(),
            new Class<?>[] { SettableStringValue.class, Setting.class },
            (p, m, args) -> {
                switch (m.getName()) {
                    case "set":
                        deviceInfoValue = (String) args[0];
                        return null;
                    case "get":
                        return deviceInfoValue;
                    case "disable":
                        deviceInfoDisabled = true;
                        return null;
                    case "enable":
                        deviceInfoDisabled = false;
                        return null;
                    default: return null;
                }
            }
        );
        return proxy(Preferences.class, (p, m, args) -> {
            if ("getStringSetting".equals(m.getName())) {
                deviceInfoValue = (String) args[3];
                return settingProxy;
            }
            return null;
        });
    }

    private ControllerHost createHost() {
        MidiOut out = proxy(MidiOut.class, (p, m, args) -> {
            if ("sendMidi".equals(m.getName())) {
                sentMidi.add(new int[] { (Integer) args[0], (Integer) args[1], (Integer) args[2] });
            } else if ("sendSysex".equals(m.getName())) {
                sentSysex.add((String) args[0]);
            }
            return null;
        });
        MidiIn in = proxy(MidiIn.class, (p, m, args) -> {
            if ("setMidiCallback".equals(m.getName())) {
                midiCallback = (ShortMidiDataReceivedCallback) args[0];
            } else if ("setSysexCallback".equals(m.getName())) {
                sysexCallback = (SysexMidiDataReceivedCallback) args[0];
            }
            return null;
        });
        Preferences prefs = preferences();
        return proxy(ControllerHost.class, (p, m, args) -> {
            switch (m.getName()) {
                case "getMidiOutPort": return out;
                case "getMidiInPort": return in;
                case "getPreferences": return prefs;
                case "createCursorTrack": return cursorTrack();
                case "createTrackBank": return trackBank((Integer) args[0]);
                case "createLastClickedParameter": return lastClickedParameter();
                case "requestFlush":
                    flushRequests++;
                    return null;
                case "scheduleTask":
                    scheduledTasks.add((Runnable) args[0]);
                    return null;
                case "println":
                    return null;
                default: return null;
            }
        });
    }

    void receiveCC(int cc, int val) {
        if (midiCallback instanceof ShortMidiMessageReceivedCallback) {
            ((ShortMidiMessageReceivedCallback) midiCallback).midiReceived(
                new ShortMidiMessage(ShortMidiMessage.CONTROL_CHANGE, cc, val));
        } else if (midiCallback != null) {
            midiCallback.midiReceived(ShortMidiMessage.CONTROL_CHANGE, cc, val);
        }
    }

    void receiveSysex(String hex) {
        if (sysexCallback != null) {
            sysexCallback.sysexDataReceived(hex);
        }
    }

    void clearSent() {
        sentMidi.clear();
        sentSysex.clear();
        flushRequests = 0;
    }
}
