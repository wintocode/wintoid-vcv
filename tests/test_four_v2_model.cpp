#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) \
    static void test_##name(); \
    static void run_##name() { \
        tests_run++; \
        printf("  %s ... ", #name); \
        test_##name(); \
        tests_passed++; \
        printf("PASS\n"); \
    } \
    static void test_##name()

#define ASSERT(cond) \
    do { if (!(cond)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } } while(0)

#define ASSERT_NEAR(a, b, eps) \
    do { float _a=(a), _b=(b); if (!isfinite(_a) || !isfinite(_b) || fabsf(_a-_b) > (eps)) { \
        printf("FAIL\n    %s:%d: %f != %f (eps=%f)\n", \
               __FILE__, __LINE__, (double)_a, (double)_b, (double)(eps)); \
        exit(1); \
    } } while(0)

#include "../src/FourV2/model.h"

TEST(algorithm_table_has_exact_edges_and_carriers)
{
    ASSERT(four_v2::ALGORITHM_COUNT == 16);
    static const four_v2::Algorithm expected[16] = {
        {{{0,0,0,0},{1,0,0,0},{0,1,0,0},{0,0,1,0}}, {1,0,0,0}},
        {{{0,0,0,0},{1,0,0,0},{0,1,0,0},{0,1,0,0}}, {1,0,0,0}},
        {{{0,0,0,0},{1,0,0,0},{1,0,0,0},{0,1,0,0}}, {1,0,0,0}},
        {{{0,0,0,0},{1,0,0,0},{0,0,0,0},{0,0,1,0}}, {1,0,1,0}},
        {{{0,0,0,0},{0,0,0,0},{0,0,0,0},{1,1,1,0}}, {1,1,1,0}},
        {{{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,1,0}}, {1,1,1,0}},
        {{{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}}, {1,1,1,1}},
        {{{0,0,0,0},{0,0,0,0},{1,1,0,0},{0,0,1,0}}, {1,1,0,0}},
        {{{0,0,0,0},{0,0,0,0},{1,1,0,0},{1,1,0,0}}, {1,1,0,0}},
        {{{0,0,0,0},{1,0,0,0},{1,0,0,0},{1,0,0,0}}, {1,0,0,0}},
        {{{0,0,0,0},{0,0,0,0},{1,0,0,0},{0,0,1,0}}, {1,1,0,0}},
        {{{0,0,0,0},{0,0,0,0},{1,0,0,0},{1,0,0,0}}, {1,1,0,0}},
        {{{0,0,0,0},{0,0,0,0},{0,0,0,0},{1,1,0,0}}, {1,1,1,0}},
        {{{0,0,0,0},{1,0,0,0},{0,0,0,0},{0,1,1,0}}, {1,0,1,0}},
        {{{0,0,0,0},{0,0,0,0},{1,0,0,0},{1,1,0,0}}, {1,1,0,0}},
        {{{0,0,0,0},{1,0,0,0},{1,0,0,0},{0,1,1,0}}, {1,0,0,0}}
    };
    for (int a = 0; a < four_v2::ALGORITHM_COUNT; ++a) {
        for (int src = 0; src < four_v2::OPERATOR_COUNT; ++src) {
            ASSERT(four_v2::ALGORITHMS[a].carrier[src] == expected[a].carrier[src]);
            for (int dst = 0; dst < four_v2::OPERATOR_COUNT; ++dst)
                ASSERT(four_v2::ALGORITHMS[a].mod[src][dst] == expected[a].mod[src][dst]);
        }
    }
}

TEST(ratios_ascend_and_round_trip)
{
    using namespace four_v2;
    ASSERT(RATIO_COUNT == 27);
    const char* expected[] = {
        "1:8","1:7","1:6","1:5","1:4","1:3","1:2","2:3","3:4","1:1","4:3","3:2",
        "2:1","3:1","4:1","5:1","6:1","7:1","8:1","9:1","10:1","11:1","12:1","13:1","14:1","15:1","16:1"
    };
    for (int i = 0; i < 27; ++i) {
        const float c = 14.f*i/26.f;
        int n, d;
        ASSERT(sscanf(expected[i], "%d:%d", &n, &d) == 2);
        ASSERT(ratio_index(c) == i);
        ASSERT(ratio_value(c) == float(n)/d);
        ASSERT(frequency_label(c, RATIO_MODE) == expected[i]);
        ASSERT_NEAR(coarse_from_ratio(float(n)/d), c, 1e-6f);
        if (i < 26) {
            float mid = 14.f*(i+.5f)/26.f;
            ASSERT(ratio_index(mid-.0001f) == i);
            ASSERT(ratio_index(mid+.0001f) == i+1);
        }
    }
    ASSERT(ratio_value(NAN) == 1.f);
    ASSERT(ratio_value(126.f/26.f) == 1.f);
}

TEST(ratio_positions_round_and_clamp)
{
    ASSERT(four_v2::ratio_index(-100.f) == 0);
    ASSERT(four_v2::ratio_index(100.f) == 26);
    ASSERT(four_v2::ratio_index(NAN) == four_v2::DEFAULT_RATIO_INDEX);
}

TEST(fixed_frequency_is_continuous_and_exponential)
{
    ASSERT_NEAR(four_v2::fixed_hz(0.f), 1.f, 1e-5f);
    ASSERT_NEAR(four_v2::fixed_hz(14.f), 10000.f, 0.1f);
    ASSERT(four_v2::fixed_hz(7.1f) > four_v2::fixed_hz(7.f));
    ASSERT(four_v2::fixed_hz(NAN) == four_v2::fixed_hz(5.f));
}

TEST(indices_modes_and_labels_are_defensive)
{
    ASSERT(four_v2::algorithm_index(-1.f) == 0);
    ASSERT(four_v2::algorithm_index(0.f) == 0);
    ASSERT(four_v2::algorithm_index(1.f) == 0);
    ASSERT(four_v2::algorithm_index(6.f) == 5);
    ASSERT(four_v2::algorithm_index(6.5f) == 6);
    ASSERT(four_v2::algorithm_index(10.f) == 9);
    ASSERT(four_v2::algorithm_index(11.f) == 10);
    ASSERT(four_v2::algorithm_index(16.f) == 15);
    ASSERT(four_v2::algorithm_index(17.f) == 15);
    ASSERT(four_v2::algorithm_index(99.f) == 15);
    ASSERT(four_v2::algorithm_index(NAN) == 0);
    ASSERT(four_v2::clamp_mode(-1.f) == four_v2::RATIO_MODE);
    ASSERT(four_v2::clamp_mode(1.f) == four_v2::FIXED_MODE);
    ASSERT(four_v2::clamp_mode(NAN) == four_v2::RATIO_MODE);
    ASSERT(four_v2::frequency_label(5.f, four_v2::RATIO_MODE) == "1:1");
    ASSERT(four_v2::frequency_label(0.f, four_v2::FIXED_MODE) == "1.0 Hz");
    ASSERT(four_v2::frequency_label(10.49f, four_v2::FIXED_MODE) == "993.4 Hz");
    ASSERT(four_v2::frequency_label(10.51f, four_v2::FIXED_MODE) == "1.0 kHz");
}

TEST(fixed_frequency_labels_include_fine_tuning)
{
    ASSERT_NEAR(four_v2::fine_multiplier(1200.f), 2.f, 1e-6f);
    ASSERT_NEAR(four_v2::fine_multiplier(-1200.f), 0.5f, 1e-6f);
    ASSERT(four_v2::frequency_label(
               0.f, four_v2::FIXED_MODE, 1200.f) == "2.0 Hz");
    ASSERT(four_v2::frequency_label(
               0.f, four_v2::FIXED_MODE, -1200.f) == "0.5 Hz");
    ASSERT(four_v2::frequency_label(
               5.f, four_v2::RATIO_MODE, 1200.f) == "1:1");
}

int main()
{
    printf("Four V2 model tests:\n");
    run_algorithm_table_has_exact_edges_and_carriers();
    run_ratios_ascend_and_round_trip();
    run_ratio_positions_round_and_clamp();
    run_fixed_frequency_is_continuous_and_exponential();
    run_indices_modes_and_labels_are_defensive();
    run_fixed_frequency_labels_include_fine_tuning();

    printf("\n%d/%d tests passed.\n", tests_passed, tests_run);
    return tests_passed == tests_run ? 0 : 1;
}
