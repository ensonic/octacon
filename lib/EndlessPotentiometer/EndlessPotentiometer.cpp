// logic for handling dual wiper pots

#include <EndlessPotentiometer.h>
#include <math.h> // for fabsf

// Hysteresis margin around the 45°/135°/225°/315° crossover (|va| == |vb|)
// to prevent active-wiper chattering from ADC noise.
static constexpr float SWITCH_HYST = 0.05f;

EndlessPotentiometer::EndlessPotentiometer() {}

float EndlessPotentiometer::update(float va, float vb) {
    // Dual-wiper endless pots output two 90°-shifted triangle/trapezoid waves
    // mapped to -1..+1. Near ±1 each wiper enters a noisy turnaround/flat zone
    // while the other wiper is right in the middle of its clean linear sweep.
    // Decode deltas solely from the wiper closest to 0, using only the sign of
    // the opposite wiper to determine direction:
    //   CW sweep: (-1, 0) -> (0, +1) -> (+1, 0) -> (0, -1) -> (-1, 0)
    float absA = fabsf(va);
    float absB = fabsf(vb);

    if (!initialized) {
        lastVa = va;
        lastVb = vb;
        useA = (absA < absB);
        initialized = true;
        return 0.0f;
    }

    if (useA && (absB + SWITCH_HYST) < absA) {
        useA = false;
    } else if (!useA && (absA + SWITCH_HYST) < absB) {
        useA = true;
    }

    // Each wiper sweeps -1..+1 (span 2.0) over half a revolution (0.5 turns),
    // so 1 unit of wiper change = 0.25 of a full revolution.
    float delta;
    if (useA) {
        delta = ((vb >= 0.0f) ? (va - lastVa) : (lastVa - va)) * 0.25f;
    } else {
        delta = ((va < 0.0f) ? (vb - lastVb) : (lastVb - vb)) * 0.25f;
    }

    if (fabsf(delta) < threshold) { // handle jitter
        return 0.0f;
    }
    lastVa = va;
    lastVb = vb;
    return delta;
}
