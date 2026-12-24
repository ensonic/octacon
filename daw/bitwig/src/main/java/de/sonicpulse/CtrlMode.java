package de.sonicpulse;

import java.util.HashMap;

import com.bitwig.extension.controller.api.ControllerHost;
import com.bitwig.extension.controller.api.CursorDevice;
import com.bitwig.extension.controller.api.CursorRemoteControlsPage;
import com.bitwig.extension.controller.api.CursorTrack;
import com.bitwig.extension.controller.api.RemoteControl;

// Control a device/track/project page of 8 parameters
public class CtrlMode extends Mode {
    private CursorTrack cursorTrack;
    private CursorDevice cursorDevice;
    private CursorRemoteControlsPage remoteControlCursor;
    private HashMap<String, String> info = new HashMap<>();
    private String[] pageNames = null;
    private int pageIx = -1;

    public CtrlMode(OctaconExtension ext, ControllerHost host) {
        super(ext);
        ledPattern = 0;
        // active device that follows UI selection
        cursorTrack = host.createCursorTrack(0, 0);
        cursorDevice = cursorTrack.createCursorDevice();
        remoteControlCursor = cursorDevice.createCursorRemoteControlsPage(NumControls);

        for (int i = 0; i < remoteControlCursor.getParameterCount(); i++) {
            final int ix = i;
            final RemoteControl param = remoteControlCursor.getParameter(i);

            param.value().addValueObserver(16384, (value) -> {
                values[ix] = value;
                sendParamValue(ix);
            });
            param.name().addValueObserver((value) -> {
                names[ix] = value;
                sendParamName(ix);
            });
            param.displayedValue().addValueObserver((value) -> {
                displayValues[ix][0] = value;
            });
            param.discreteValueCount().addValueObserver((value) -> {
                ticks[ix] = Math.max(0, value);
                sendParamTicks(ix);
            });
            param.hasAutomation().addValueObserver((value) -> {
                if (value) {
                    flags[ix] |= Flag_HasAutomation;
                } else {
                    flags[ix] &= ~Flag_HasAutomation;
                }
                sendParamFlags(ix);
            });
        }

        cursorTrack.name().addValueObserver((value) -> {
            info.put("track", value != null ? value : "");
            updateInfoString();
        });
        cursorDevice.name().addValueObserver((value) -> {
            info.put("device", value != null ? value : "");
            updateInfoString();
        });
        // TODO: this works for device/preset-pages, but not for module/modulator pages ??
        // e.g. open Polymer and select "Union" or "Vibrato"
        // Same issue in js, reported to Bitwig in 06/2025
        remoteControlCursor.getName().addValueObserver((value) -> {
            if (value == null || value.isEmpty()) {
                return;
            }
            info.put("page", value);
            updateInfoString();
        });
        // complex workaround to get all page-names (see TODO above)
        remoteControlCursor.pageNames().addValueObserver((value) -> {
            pageNames = value;
            updatePageName();
        });
        remoteControlCursor.selectedPageIndex().addValueObserver((value) -> {
            pageIx = value;
            updatePageName();
        });

    }

    private void updatePageName() {
        if (pageIx < 0 || pageNames == null || pageNames.length <= pageIx) {
            info.put("page", "");
        } else {
            info.put("page", pageNames[pageIx]);
        }
        updateInfoString();
    }

    private void setIndications(boolean enabled) {
        for (int i = 0; i < remoteControlCursor.getParameterCount(); i++) {
            remoteControlCursor.getParameter(i).setIndication(enabled);
        }
    }

    @Override
    public void activate() {
        setIndications(true);
        super.activate();
    }

    @Override
    public void deactivate() {
        super.deactivate();
        setIndications(false);
    }

    @Override
    public void handleValue(int ix, int data1, int data2) {
        remoteControlCursor.getParameter(ix).value().set(values[ix], 16384);
    }

    @Override
    public void updateInfoString() {
        if (!active) {
            return;
        }
        sendInfoString(String.format("%s/%s/%s",
            info.getOrDefault("track", ""),
            info.getOrDefault("device", ""),
            info.getOrDefault("page", "")));
    }
}
