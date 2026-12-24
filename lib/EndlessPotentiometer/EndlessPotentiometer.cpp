// logic for handling dual wiper pots

#include <EndlessPotentiometer.h>
#include <math.h> // for fabs, atan2

static const float PI2 = M_PI + M_PI;

EndlessPotentiometer::EndlessPotentiometer() {}

float EndlessPotentiometer::update(float va, float vb) {
    // atan2 is meant for cos and sin, but we actually have triangles
    // map them to -1 .. +1 range
    // the function takes (y,x) but it doesn't mater as we care about the delta
    float angle = atan2f(vb, va);
    // map angle from -pi .. pi -> 0.0 .. 1.0 (and flip) 
    float value = 0.5f - (angle / PI2);
    if (!initialized) {
        last = value;
        initialized = true;
        return 0.0f;
    }
    float delta = value - last;
    if (delta > 0.5f) { // handle 0° -> 360° transition (CCW)
        delta -= 1.0f;
    } else if (delta < -0.5f) { // handle 360° -> 0° transition (CW)
        delta += 1.0f;
    }
    if (fabsf(delta) < threshold) { // handle jitter
        return 0.0f;
    }
    last = value;
    return delta;
}
