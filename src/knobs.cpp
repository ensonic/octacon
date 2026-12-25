// knob handlers code

#include <debug.h>
#include <knobs.h>

#include <math.h>

extern Debug dbg;

// use analogReadResolution(12); to activate this resolution, default is 10
static const int ADC_100_PCT = (1<<12);
static const int ADC_50_PCT = (ADC_100_PCT>>1);

// Burst-oversample one wiper: discard 1 dummy read after ADC/mux switch, then
// take 18 consecutive samples, drop the min and max outlier spikes, and average 16.
static int readOversampled(admux::Mux *mux) {
    constexpr int numAvgSamples = 16;
    constexpr int numReads = numAvgSamples + 2;
    (void)mux->read(); // discard first conversion after ADC/mux channel switch
    int first = mux->read();
    int sum = first;
    int minV = first;
    int maxV = first;
    for (int s = 1; s < numReads; s++) {
        int v = mux->read();
        sum += v;
        if (v < minV) minV = v;
        if (v > maxV) maxV = v;
    }
    sum -= (minV + maxV);
    return (sum + (numAvgSamples >> 1)) / numAvgSamples;
}

/* which pot to debug (press button to switch)
static int dbgix=0;
static int vami=ADC_100_PCT,vama=0;
static int vbmi=ADC_100_PCT,vbma=0;
*/

Knobs::Knobs(admux::Mux *vala,admux::Mux *valb, admux::Mux *btn, int8_t *kmap) : vala(vala), valb(valb), btn(btn) , kmap(kmap) {
    float threshold_pct = (float)threshold / (float)ADC_100_PCT;
    for (unsigned i = 0; i < numParams; i++) {
        pots[i].threshold = threshold_pct;
    }
}

void Knobs::begin(void) {
    analogReadResolution(12);
    for (unsigned i = 0; i < numParams; i++) {
        vala->channel(kmap[i]);
        delayMicroseconds(30); // let 20k pot + CD74HC4051 mux settle to 12-bit accuracy
        auto va = mavgA[i].update(readOversampled(vala));
        auto vb = mavgB[i].update(readOversampled(valb));
        float vaf = (float)(va - ADC_50_PCT) / (float)ADC_50_PCT;
        float vbf = (float)(vb - ADC_50_PCT) / (float)ADC_50_PCT;
        pots[i].update(vaf, vbf);
        buttons[i] = !btn->read();
        clipped[i] = false;
    }
}

void Knobs::tick(void) {
    for (unsigned i = 0; i < numParams; i++) {
        // it is enough to drive one multiplexer address, as we use the same 
        // S{0,1,2} pins for all 3 multiplexers
        vala->channel(kmap[i]);
        delayMicroseconds(30); // let 20k pot + CD74HC4051 mux settle to 12-bit accuracy

        auto va = mavgA[i].update(readOversampled(vala));
        auto vb = mavgB[i].update(readOversampled(valb));
       
        // see plot.py
        /*if (i==0) {
            dbg.printf("plt:%d,%d\n", va, vb);
        }*/
        /* DEBUG
        if (i == dbgix) {
            if (va > vama) vama=va;
            else if (va < vami) vami=va;
            if (vb > vbma) vbma=vb;
            else if (vb < vbmi) vbmi=vb;
        } */

        float vaf = (float)(va-ADC_50_PCT)/(float)ADC_50_PCT;
        float vbf = (float)(vb-ADC_50_PCT)/(float)ADC_50_PCT;
        float potDelta = pots[i].update(vaf, vbf);
        int delta = 0;
        if (active && potDelta != 0.0f) {
            float fdelta = frac[i] + scale * potDelta;
            delta = (int)fdelta;
            frac[i] = fdelta - delta;
        }
        if (active && vcb && abs(delta) > 0) {
            lastTs[i] = millis();
            int v=values[i];
            if ( v + delta > maxV) {
                //dbg.printf("clip upper: %d + %d\n", v, delta);
                delta = maxV - values[i];
                frac[i] = 0.0f;
                clipped[i] = !clipped[i];
            } else if (v + delta < minV) {
                //dbg.printf("clip lower: %d + %d\n", v, delta);
                delta = minV - values[i];
                frac[i] = 0.0f;
                clipped[i] = !clipped[i];
            } else {
                clipped[i] = false;
            }
            if (abs(delta) > 0) {
                v += delta;
                vcb(i, v, delta);
                /* DEBUG
                if (i == dbgix) {
                    dbg.printf("%1d: v=%5d, d=%+5d, va=%5d..%5d..%5d, vb=%5d..%5d..%5d\n",
                        i, v, delta, vami,va, vama, vbmi, vb, vbma);
                } */
            }
            values[i] = v;
        } else {
            clipped[i] = false;
        }
 
        // buttons are active-low (INPUT_PULLUP): 1 = pressed, 0 = released
        auto button = !btn->read();
        if (button != buttons[i]) {
            buttons[i] = button;
            if (active && bcb) {
                bcb(i, button);
            }
            /* DEBUG
            if (button == 0) {
                vami=vbmi=ADC_100_PCT;
                vama=vbma=0;
                dbgix = i;
            } */
        }
    }    
}

void Knobs::setActive(bool active) {
    this->active = active;
    if (!active) {
        for (unsigned i = 0; i < numParams; i++) {
            clipped[i] = false;
            frac[i] = 0.0f;
        }
    }
}

void Knobs::setLimits(int mi, int ma) {
    minV = mi;
    maxV = ma;
    scale = (float)((1+ma)-mi);
}

void Knobs::setValue(int val) {
    for (unsigned i = 0; i < numParams; i++) {
       values[i] = val;
       frac[i] = 0.0f;
    }
}

bool Knobs::setValue(unsigned ix, int val) {
    if (ix >= numParams) return false;
    if ((millis() - lastTs[ix]) < 100) return false;

    if (val < minV) val = minV;
    else if (val > maxV) val = maxV;
    values[ix] = val;
    frac[ix] = 0.0f;
    return true;
}

int Knobs::getValue(unsigned ix) {
    if (ix >= numParams) return 0;
    return values[ix];
}

void Knobs::attachValueCallback(valueCallback_t callback) {
    vcb = callback;
}

void Knobs::attachButtonCallback(buttonCallback_t callback) {
    bcb = callback;
}
