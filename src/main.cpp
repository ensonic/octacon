// octacon midi controller

#include <config.h>

// hardware variant to build
#if HW_VER == 1
#include <hw.v1.h>
#elif HW_VER == 2
#include <hw.v2.h>
#endif


static boolean active = false;

// callbacks

static void valueCB(unsigned int ix,int value,int delta) {
    if (!active) return;
    dbg.printf("Knob[%u]: Value = %d | Delta = %d\n", ix, value, delta);
    ui.setValue(ix, value);
    mio.sendValueCC(ix, value);
}

static void buttonCB(unsigned int ix, int state) {
    if (!active) return;
    dbg.printf("Button:[%u]; State= %d\n", ix, state);
    mio.sendButtonCC(ix, state*64);
}

void setup() {
    unsigned long ts0 = millis();
    leds.begin(); // call early to reset to black
    dbg.init();
    dbg.printf("Setup start (HW v%u, FW v%u.%u.%u)\n",
        HW_VER, FW_VER_MAJOR, FW_VER_MINOR, FW_VER_PATCH);
    mio.init(); // call early to ensure usb-id is set

    pinMode(LED_BUILTIN, OUTPUT);
    // Force onboard SMPS into fixed-frequency PWM mode (GPIO23 = PS) to reduce 3.3V ADC ripple
    pinMode(23, OUTPUT);
    digitalWrite(23, HIGH);

    ui.init();

    knobs.setLimits(0,VAL_MAX);
    knobs.setValue(0);
    knobs.attachButtonCallback(buttonCB);
    knobs.attachValueCallback(valueCB);
    knobs.begin();

    capsense.begin();

    leds.setFlash(knobs.getClipped()); // connected via pointer
    leds.setBrightness(0.05);
    ui.begin();
    dbg.printf("Setup done: %lu ms\n", millis()-ts0);
}

// run midi at full speed
// don't poll the knobs too quickly though
void loop() {
    unsigned long m=millis();
    static unsigned long tk = 0;
    if (m - tk > 20) {
        knobs.tick();
        leds.setColors(); // apply flashing effect on clipping
        tk = m;
    }

    mio.tick();

    static unsigned long tb = 0;
    static bool blink = false;
    if (m - tb > 500)  {
        digitalWrite(LED_BUILTIN, blink);
        blink = !blink;
        tb = m;
        /* DEBUG
        leds.SetBrightness((blink ? 0.2 : 0.3));
        */
    }

    static unsigned long tt = 0;
    static unsigned long touch_wait = 25;
    static boolean touched = false;
    if (m - tt >= touch_wait)  {
        touch_wait = 25;
        // csv is the discharge time, if long, the sensor has been touched
        unsigned long csv = capsense.touch();
        //dbg.printf("CapSensor: %lf µs\n", csv);
        if (!touched && csv > 1500) {
            touched = true;
            touch_wait = 250;
            dbg.printf("CapSensor: touch    : %lu µs\n", csv);
            active = !active;
            knobs.setActive(active);
            leds.setBrightness(active ? 0.3 : 0.05);
        } else if (touched && csv < 750) {
            touched = false;
            touch_wait = 250;
            dbg.printf("CapSensor: released : %lu µs\n", csv);
        }
        tt = m;
    }
}
