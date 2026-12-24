// simple moving average


#include <mavg.h>

MAvg::MAvg() {}

int MAvg::update(int newValue) {
    if (!initialized) {
        for (unsigned i = 0; i < size; i++) {
            hist[i] = newValue;
        }
        accu = newValue << bits;
        initialized = true;
        return newValue;
    }
    int oldValue = hist[ix];
    accu = (accu - oldValue) + newValue;
    hist[ix] = newValue;
    ix = (ix + 1) & ixMask;
    return accu >> bits;
}