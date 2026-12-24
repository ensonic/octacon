// knob handlers code

#ifndef SRC_KNOBS_H
#define SRC_KNOBS_H

#include <EndlessPotentiometer.h>
#include <Mux.h>
#include <mavg.h>
#include <config.h>

using valueCallback_t = void (*)(unsigned ix, int value, int delta);
using buttonCallback_t = void (*)(unsigned ix, int state);

class Knobs {
public:
    Knobs(admux::Mux *vala,admux::Mux *valb, admux::Mux *btn, int8_t *kmap); 

    void begin(void);
    void tick(void);

    void setActive(bool active);
    void setLimits(int mi, int ma);
    void setValue(int val);
    bool setValue(unsigned ix, int val);
    int getValue(unsigned ix);
    bool* getClipped() { return clipped; }

    void attachValueCallback(valueCallback_t callback);
    void attachButtonCallback(buttonCallback_t callback);

private:
    admux::Mux *vala,*valb, *btn;
    buttonCallback_t bcb = nullptr;
    valueCallback_t vcb = nullptr;
    bool active = false;
    int minV = 0, maxV = 0;
    float scale = 0.0f;
    // ignore changes less than this in the adc range
    int threshold = 14;
    int values[numParams] = {0,};
    float frac[numParams] = {0.0f,};
    int buttons[numParams] = {0,};
    bool clipped[numParams] = {false,};
    // ignore value changes when we turn the know to prevent jumps
    unsigned long lastTs[numParams] = {0,};
    // index mapping
    int8_t *kmap;

    // moving averages for analog reads
    MAvg mavgA[numParams], mavgB[numParams];
    // analog reads to movements
    EndlessPotentiometer pots[numParams];
};

#endif // SRC_KNOBS_H