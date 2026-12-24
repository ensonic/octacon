// midi handling code

#ifndef SRC_MIDI_IO_H
#define SRC_MIDI_IO_H

#include <Adafruit_TinyUSB.h>
#include <MIDI.h>
#include <config.h>

enum class SysExCmd : byte {
    ParamName,      // receive parameter names
    PrettyValue,    // receive human readable parameter values
    DawSync,        // daw attached?
    LedPattern,     // chose on of the supported led (color) patterns
    Info,           // info message shown in the middle
    Ticks,          // number of ticks for a discrete parameter
    Flags,          // boolean flags for the parameter
};

class MidiIO {
public:
    MidiIO(void);

    void init(void);
    void tick(void);

    void sendValueCC(uint8_t cc, int v);
    void sendButtonCC(uint8_t cc, int v);
    void sendIdentityReply(void);

private:
    using MidiTransport = MIDI_NAMESPACE::SerialMIDI<Adafruit_USBD_MIDI>;
    using MidiInterface = MIDI_NAMESPACE::MidiInterface<MidiTransport>;

    MidiTransport midiTransport;
    MidiInterface midiInterface;
};

#endif // SRC_MIDI_IO_H