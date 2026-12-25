#include <unity.h>
#include <math.h>

#include "EndlessPotentiometer.h"

void setUp(void) {}           // before test
void tearDown(void) {}        // after test

const float MAX_ADC_VALUE=1.0;
const float MID_ADC_VALUE=0.0;
const float MIN_ADC_VALUE=-1.0;
const float V0 = 0.0;
const float step = 1.0/360.0; // 1°

void init_pot(EndlessPotentiometer &p) {
    // start from a defined position
    p.update(MID_ADC_VALUE, MAX_ADC_VALUE);
}

void test_no_movement() {
    EndlessPotentiometer p;
    init_pot(p);

    float v1 = p.update(MID_ADC_VALUE, MAX_ADC_VALUE);
    float v2 = p.update(MID_ADC_VALUE, MAX_ADC_VALUE);
    TEST_ASSERT_EQUAL_FLOAT(V0, v2);
    TEST_ASSERT_EQUAL_FLOAT(v1, v2);
}

void test_move_ccw() {
    EndlessPotentiometer p;
    init_pot(p);

    float v1 = p.update(MID_ADC_VALUE, MAX_ADC_VALUE);
    float v2 = p.update(MID_ADC_VALUE-step, MAX_ADC_VALUE-step);
    TEST_ASSERT_NOT_EQUAL_FLOAT(0.0, v2);
    TEST_ASSERT_LESS_THAN_FLOAT(v1, v2); // v2 < v1
}

void test_move_cw() {
    EndlessPotentiometer p;
    init_pot(p);

    float v1 = p.update(MID_ADC_VALUE, MAX_ADC_VALUE);
    float v2 = p.update(MID_ADC_VALUE+step, MAX_ADC_VALUE-step);
    TEST_ASSERT_NOT_EQUAL_FLOAT(0.0, v2);
    TEST_ASSERT_GREATER_THAN_FLOAT(v1, v2); // v2 > v1
}

void test_wrap_cw() {
    EndlessPotentiometer p;
    // just before 360° -> 0° wrap (va = -1, vb < 0 -> value close to 1.0)
    p.update(MIN_ADC_VALUE, -0.05f);
    // cross wrap boundary CW (va = -1, vb > 0 -> value close to 0.0)
    float d = p.update(MIN_ADC_VALUE, 0.05f);
    TEST_ASSERT_GREATER_THAN_FLOAT(0.0f, d);
    TEST_ASSERT_LESS_THAN_FLOAT(0.05f, d);
}

void test_wrap_ccw() {
    EndlessPotentiometer p;
    // just after 0° wrap (va = -1, vb > 0 -> value close to 0.0)
    p.update(MIN_ADC_VALUE, 0.05f);
    // cross wrap boundary CCW (va = -1, vb < 0 -> value close to 1.0)
    float d = p.update(MIN_ADC_VALUE, -0.05f);
    TEST_ASSERT_LESS_THAN_FLOAT(0.0f, d);
    TEST_ASSERT_GREATER_THAN_FLOAT(-0.05f, d);
}

void test_jitter_at_wrap() {
    EndlessPotentiometer p;
    // position just below 1.0 (before enabling threshold)
    p.update(MIN_ADC_VALUE, -0.01f);
    p.threshold = 0.01f;
    // small CW oscillation across wrap boundary (~0.003 of a full turn < 0.01)
    float d1 = p.update(MIN_ADC_VALUE, 0.01f);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, d1);

    // position just above 0.0 (before enabling threshold)
    EndlessPotentiometer p2;
    p2.update(MIN_ADC_VALUE, 0.01f);
    p2.threshold = 0.01f;
    // small CCW oscillation across wrap boundary (~0.003 of a full turn < 0.01)
    float d2 = p2.update(MIN_ADC_VALUE, -0.01f);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, d2);
}

void test_first_update_returns_zero() {
    EndlessPotentiometer p;
    float d = p.update(MID_ADC_VALUE, MAX_ADC_VALUE);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, d);
}

void test_full_revolution_cw_and_ccw() {
    EndlessPotentiometer p;
    const int steps = 360;
    const float twoPi = 2.0f * (float)M_PI;
    // Start at angle = 0 -> (cos, sin) = (1, 0)
    p.update(1.0f, 0.0f);

    // Full CW revolution (angle decreases from 0 to -2*pi, value increases by +1.0)
    float sumCw = 0.0f;
    for (int i = 1; i <= steps; i++) {
        float a = -(twoPi * i) / steps;
        sumCw += p.update(cosf(a), sinf(a));
    }
    TEST_ASSERT_FLOAT_WITHIN(0.002f, 1.0f, sumCw);

    // Full CCW revolution (angle increases from 0 to +2*pi, value decreases by -1.0)
    float sumCcw = 0.0f;
    for (int i = 1; i <= steps; i++) {
        float a = (twoPi * i) / steps;
        sumCcw += p.update(cosf(a), sinf(a));
    }
    TEST_ASSERT_FLOAT_WITHIN(0.002f, -1.0f, sumCcw);
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_first_update_returns_zero);
    RUN_TEST(test_no_movement);
    RUN_TEST(test_move_ccw);
    RUN_TEST(test_move_cw);
    RUN_TEST(test_wrap_cw);
    RUN_TEST(test_wrap_ccw);
    RUN_TEST(test_jitter_at_wrap);
    RUN_TEST(test_full_revolution_cw_and_ccw);
    UNITY_END();
}
