#include <unity.h>

#include "mavg.h"

void setUp(void) {}
void tearDown(void) {}

void test_first_sample_seeds_window() {
    MAvg avg;
    TEST_ASSERT_EQUAL_INT(2048, avg.update(2048));
    TEST_ASSERT_EQUAL_INT(2048, avg.update(2048));
}

void test_step_response_converges_in_four_samples() {
    MAvg avg;
    TEST_ASSERT_EQUAL_INT(1000, avg.update(1000));
    TEST_ASSERT_EQUAL_INT(1250, avg.update(2000));
    TEST_ASSERT_EQUAL_INT(1500, avg.update(2000));
    TEST_ASSERT_EQUAL_INT(1750, avg.update(2000));
    TEST_ASSERT_EQUAL_INT(2000, avg.update(2000));
    TEST_ASSERT_EQUAL_INT(2000, avg.update(2000));
}

void test_zero_initial_sample() {
    MAvg avg;
    TEST_ASSERT_EQUAL_INT(0, avg.update(0));
    TEST_ASSERT_EQUAL_INT(100, avg.update(400));
    TEST_ASSERT_EQUAL_INT(200, avg.update(400));
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_first_sample_seeds_window);
    RUN_TEST(test_step_response_converges_in_four_samples);
    RUN_TEST(test_zero_initial_sample);
    UNITY_END();
}
