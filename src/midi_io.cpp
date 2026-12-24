// midi handling code

#include <debug.h>
#include <knobs.h>
#include <leds.h>
#include <midi_io.h>
#include <ui.h>

extern Debug dbg;
extern Leds leds;
extern UI ui;
extern Knobs knobs;
extern MidiIO mio;

Adafruit_USBD_MIDI usbMidi;

//midi::MidiInterface<midi::SerialMIDI<Adafruit_USBD_MIDI>> MIDI;

static void midiControlChangeCB(uint8_t channel, uint8_t cc, uint8_t value) {
    int ix = -1;
    int v = value & 0x7F;
#ifdef CTRL_HIRES
    if (cc >= CC_MSB_ValueBase && cc < CC_MSB_ValueBase + numParams) {
        ix = cc - CC_MSB_ValueBase;
        v <<= 7;
    } else if (cc >= CC_LSB_ValueBase && cc < CC_LSB_ValueBase + numParams) {
        ix = cc - CC_LSB_ValueBase;
        v = (knobs.getValue(ix) & ~0x7F) | v;
    }
#else
    if (cc >= CC_MSB_ValueBase && cc < CC_MSB_ValueBase + numParams) {
        ix = cc - CC_MSB_ValueBase;
    }
#endif
    if (ix >= 0 && knobs.setValue(ix, v)) {
        ui.setValue(ix, v);
    }
}

static void midiSysExParamName(byte *data, unsigned size) {
    // param-ix, length, data
    if (size < 2 || size < 2U + data[1]) {
        dbg.printf("sysexcmd-%u too short\n", SysExCmd::ParamName);
        return;
    }
    ui.setName(data[0], (char *)(&data[2]), data[1]);
}

static void midiSysExPrettyValue(byte *data, unsigned size) {
    // param-ix, length, data
    if (size < 2 || size < 2U + data[1]) {
        dbg.printf("sysexcmd-%u too short\n", SysExCmd::PrettyValue);
        return;
    }
    ui.setPrettyValue(data[0], (char *)(&data[2]), data[1]);
}

static void midiSysExDawSync(byte *data, unsigned size) {
    // on/off
    if (size < 1) {
        dbg.printf("sysexcmd-%u too short\n", SysExCmd::DawSync);
        return;
    }
    ui.enableExtInfo(data[0]>0);
    if (!data[0]) {
        // reset addition modes when exiting daw-mode
        leds.setPattern(0);
        ui.setInfo("", 0);
    }
}

static void midiSysExLedPattern(byte *data, unsigned size) {
    // pattern
    if (size < 1) {
        dbg.printf("sysexcmd-%u too short\n", SysExCmd::LedPattern);
        return;
    }
    leds.setPattern(data[0]);
}

static void midiSysExInfo(byte *data, unsigned size) {
    // length, data
    if (size < 1 || size < 1U + data[0]) {
        dbg.printf("sysexcmd-%u too short\n", SysExCmd::Info);
        return;
    }
    ui.setInfo((char *)(&data[1]), data[0]);
}

static void midiSysExTicks(byte *data, unsigned size) {
   // param-ix, value
   if (size < 2) {
       dbg.printf("sysexcmd-%u too short\n", SysExCmd::Ticks);
       return;
   }
   ui.setTicks(data[0], data[1]);
}

static void midiSysExFlags(byte *data, unsigned size) {
   // param-ix, value
   if (size < 2) {
       dbg.printf("sysexcmd-%u too short\n", SysExCmd::Flags);
       return;
   }
   ui.setFlags(data[0], data[1]);
}

static void midiSysExCB(byte * data, unsigned size) {
    // min size is 'F0 7D' + cmd + 'F7'
    if (size < 4 || data[0] != 0xF0 || data[size-1] != 0xF7) {
        dbg.println("bad sysex");
        return;
    }
    // Universal Non-Real-Time SysEx: Identity Request (F0 7E <dev> 06 01 F7)
    if (data[1] == 0x7E) {
        if (size == 6 && (data[2] == 0x7F || data[2] == 0x00) &&
            data[3] == 0x06 && data[4] == 0x01) {
            mio.sendIdentityReply();
        }
        return;
    }
    if (data[1] != 0x7D) {
        dbg.println("bad sysex");
        return;
    }
    auto cmd = SysExCmd(data[2]);
    data=&data[3]; size -=4;
    switch(cmd) {
        case SysExCmd::ParamName:
            midiSysExParamName(data, size);
            break;
        case SysExCmd::PrettyValue:
            midiSysExPrettyValue(data, size);
            break;
        case SysExCmd::DawSync:
            midiSysExDawSync(data, size);
            break;
        case SysExCmd::LedPattern:
            midiSysExLedPattern(data, size);
            break;
        case SysExCmd::Info:
            midiSysExInfo(data, size);
            break;
        case SysExCmd::Ticks:
            midiSysExTicks(data, size);
            break;
        case SysExCmd::Flags:
            midiSysExFlags(data, size);
            break;
        default:
            dbg.println("sysex: unknown cmd");
            break;
    }
}

MidiIO::MidiIO(void) : midiTransport(usbMidi), midiInterface((MidiTransport&)midiTransport) {}

void MidiIO::init(void) {
    TinyUSBDevice.setManufacturerDescriptor("Ensonic");
    TinyUSBDevice.setProductDescriptor("Octacon");
    if (!usbMidi.begin()) {
        dbg.println("Starting usbMidi failed");
    }
    midiInterface.begin(MIDI_CHANNEL_OMNI);
    midiInterface.turnThruOff();
    midiInterface.setHandleControlChange(midiControlChangeCB);
    midiInterface.setHandleSystemExclusive(midiSysExCB);
    while( !TinyUSBDevice.mounted() ) delay(1);
}

void MidiIO::tick(void) {
    midiInterface.read();
}

void MidiIO::sendValueCC(uint8_t cc, int v) {
#ifdef CTRL_HIRES    
    midiInterface.sendControlChange(CC_MSB_ValueBase + cc, v>>7, 1);
    midiInterface.sendControlChange(CC_LSB_ValueBase + cc, v & 127, 1);
#else
    midiInterface.sendControlChange(CC_MSB_ValueBase + cc, v, 1);
#endif
}

void MidiIO::sendButtonCC(uint8_t cc, int v) {
    midiInterface.sendControlChange(CC_ButtonBase + cc, v, 1);
}

void MidiIO::sendIdentityReply(void) {
    // Universal Non-Real-Time SysEx: Identity Reply (MIDI 1.0 spec)
    // F0 7E <dev=00> 06 02 <mfr=7D> <fam=01 00> <hw_lo hw_hi> <fw_maj fw_min fw_pat 00> F7
    const byte payload[] = {
        0x7E,
        0x00,
        0x06, 0x02,
        0x7D,
        0x01, 0x00,
        HW_VER & 0x7F, 0x00,
        FW_VER_MAJOR & 0x7F,
        FW_VER_MINOR & 0x7F,
        FW_VER_PATCH & 0x7F,
        0x00,
    };
    dbg.printf("SysEx: identity HW v%u, FW v%u.%u.%u\n",
        HW_VER, FW_VER_MAJOR, FW_VER_MINOR, FW_VER_PATCH);
    midiInterface.sendSysEx(sizeof(payload), payload, false);
}