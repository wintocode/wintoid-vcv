#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>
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
    } } while (0)

#define ASSERT_NEAR(a, b, eps) \
    do { float _a = (a), _b = (b); if (!isfinite(_a) || !isfinite(_b) || fabsf(_a - _b) > (eps)) { \
        printf("FAIL\n    %s:%d: %f != %f (eps=%f)\n", \
               __FILE__, __LINE__, (double)_a, (double)_b, (double)(eps)); \
        exit(1); \
    } } while (0)

#include "../src/FourV2/dsp.h"

TEST(additive_modulation_has_conventional_sensitivity_and_clipping)
{
    using four_v2::additive_modulated_unit_value;
    struct Case { float base, cv, depth, expected; bool connected; };
    const Case cases[] = {
        {.2f, 0, 1, .2f, true}, {.2f, 0, -1, .2f, true},
        {.2f, 10, 1, .2f, false}, {0, 5, 1, .5f, true},
        {.8f, 5, 1, 1, true}, {.2f, 5, -1, 0, true},
        {0, 20, .25f, .5f, true}, {1, -20, .25f, .5f, true},
        {.2f, NAN, 1, .2f, true}, {.2f, 10, NAN, .2f, true},
        {NAN, 0, 1, 0, true}, {.5f, 5, 1, 1, true},
        {.5f, -5, 1, 0, true}, {.3f, 100, 0, .3f, true},
        {2, 0, 1, 1, true}, {-1, 0, -1, 0, true},
        {0, 5, 2, .5f, true}, {1, 5, -2, .5f, true},
        {.2f, INFINITY, 1, .2f, true}, {.2f, -INFINITY, 1, .2f, true},
        {INFINITY, 0, 1, 0, true}, {.2f, 10, INFINITY, .2f, true},
        {.2f, FLT_MAX, 1, 1, true}, {.8f, -FLT_MAX, 1, 0, true},
    };
    for (const auto& c : cases)
        ASSERT_NEAR(additive_modulated_unit_value(c.base, c.cv, c.depth,
                                                 c.connected), c.expected, 1e-6f);
    ASSERT_NEAR(four_v2::modulated_unit_value(.2f, 0, 1, true,
        four_v2::LEGACY_MODULATION), .5f, 1e-6f);
    ASSERT_NEAR(four_v2::modulated_unit_value(.2f, 0, 1, true,
        four_v2::ADDITIVE_MODULATION), .2f, 1e-6f);
}

TEST(additive_modulation_bounded_sweep)
{
    const float bases[] = {0, .2f, .5f, .8f, 1};
    const float cvs[] = {-20, -10, -5, 0, 5, 10, 20};
    const float depths[] = {-1, -.25f, 0, .25f, 1};
    for (float b : bases) for (float v : cvs) for (float a : depths)
        for (bool connected : {false, true}) {
            const double raw = connected ? (double)b + (double)v * a / 10. : b;
            const float want = (float)fmax(0., fmin(1., raw));
            const float got = four_v2::additive_modulated_unit_value(b, v, a, connected);
            ASSERT(isfinite(got) && got >= 0 && got <= 1);
            ASSERT_NEAR(got, want, 1e-6f);
        }
}

TEST(modulation_normalization_is_identity_when_input_is_disconnected)
{
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.8f, 10.f, 0.5f, false), 0.8f, 0.f);
}

TEST(modulation_normalization_is_identity_when_attenuverter_is_zero)
{
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.37f, -10.f, 0.f, true), 0.37f, 0.f);
}

TEST(modulation_normalization_is_identity_when_excursion_fits_unit_range)
{
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.f, 10.f, 0.f, true), 0.f, 0.f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        1.f, -10.f, 0.f, true), 1.f, 0.f);
}

TEST(modulation_normalization_expands_the_upper_bound)
{
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.8f, -10.f, 0.5f, true), 0.3f / 1.3f, 1e-6f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.8f, 0.f, 0.5f, true), 0.8f / 1.3f, 1e-6f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.8f, 10.f, 0.5f, true), 1.f, 1e-6f);
}

TEST(modulation_normalization_expands_the_lower_bound)
{
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.2f, -10.f, 0.5f, true), 0.f, 1e-6f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.2f, 0.f, 0.5f, true), 0.5f / 1.3f, 1e-6f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.2f, 10.f, 0.5f, true), 1.f / 1.3f, 1e-6f);
}

TEST(modulation_normalization_expands_both_bounds)
{
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.5f, -10.f, 1.f, true), 0.f, 1e-6f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.5f, 0.f, 1.f, true), 0.5f, 1e-6f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.5f, 10.f, 1.f, true), 1.f, 1e-6f);
}

TEST(negative_attenuverter_reverses_phase_without_changing_excursion)
{
    for (int volts = -10; volts <= 10; ++volts)
    {
        const float positive = four_v2::normalize_modulated_unit_value(
            0.8f, (float)volts, 0.5f, true);
        const float negative = four_v2::normalize_modulated_unit_value(
            0.8f, (float)-volts, -0.5f, true);
        ASSERT_NEAR(positive, negative, 1e-6f);
    }
}

TEST(sampled_sine_remains_affine_without_clipped_plateaus)
{
    int lowerBoundarySamples = 0;
    int upperBoundarySamples = 0;
    for (int i = 0; i < 64; ++i)
    {
        const float sine = sinf(four_v2::TWO_PI * (float)i / 64.f);
        const float actual = four_v2::normalize_modulated_unit_value(
            0.8f, sine * 10.f, 0.5f, true);
        const float expected = (0.8f + sine * 0.5f) / 1.3f;
        ASSERT_NEAR(actual, expected, 1e-6f);
        if (actual <= 1e-6f)
            ++lowerBoundarySamples;
        if (actual >= 1.f - 1e-6f)
            ++upperBoundarySamples;
    }
    ASSERT(lowerBoundarySamples == 0);
    ASSERT(upperBoundarySamples == 1);
}

TEST(modulation_normalization_sanitizes_non_finite_values)
{
    const float nonFiniteBase = four_v2::normalize_modulated_unit_value(
        NAN, 10.f, 0.5f, true);
    const float nonFiniteCv = four_v2::normalize_modulated_unit_value(
        0.8f, INFINITY, 0.5f, true);
    const float nonFiniteAtten = four_v2::normalize_modulated_unit_value(
        0.8f, 10.f, NAN, true);
    ASSERT(isfinite(nonFiniteBase));
    ASSERT_NEAR(nonFiniteBase, 1.f / 1.5f, 1e-6f);
    ASSERT_NEAR(nonFiniteCv, 0.8f / 1.3f, 1e-6f);
    ASSERT_NEAR(nonFiniteAtten, 0.8f, 0.f);
}

TEST(modulation_normalization_clamps_voltages_beyond_rack_range)
{
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.8f, 100.f, 0.5f, true), 1.f, 1e-6f);
    ASSERT_NEAR(four_v2::normalize_modulated_unit_value(
        0.8f, -100.f, 0.5f, true), 0.3f / 1.3f, 1e-6f);
}

TEST(oscillator_sine_landmarks)
{
    ASSERT_NEAR(four_v2::oscillator_sine(0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(four_v2::oscillator_sine(0.25f), 1.0f, 1e-6f);
    ASSERT_NEAR(four_v2::oscillator_sine(0.5f), 0.0f, 1e-6f);
}

TEST(phase_advance_wraps)
{
    float phase = 0.999f;
    four_v2::phase_advance(phase, 0.01f);
    ASSERT(phase >= 0.0f && phase < 1.0f);
    ASSERT_NEAR(phase, 0.009f, 1e-6f);
}

TEST(frequency_helpers_preserve_v1_behavior)
{
    ASSERT_NEAR(four_v2::calc_frequency_ratio(440.0f, 2.0f, 1.0f),
                880.0f, 0.01f);
    ASSERT_NEAR(four_v2::calc_frequency_fixed(1000.0f, 1.0f),
                1000.0f, 0.01f);
}

TEST(warp_landmarks_are_preserved)
{
    ASSERT_NEAR(four_v2::wave_warp(0.25f, 0.f), 1.f, 1e-5f);
    ASSERT_NEAR(four_v2::wave_warp(0.25f, 1.f / 3.f), 1.f, 0.15f);
    ASSERT(four_v2::wave_warp(0.99f, 2.f / 3.f) > 0.5f);
    ASSERT(four_v2::wave_warp(0.25f, 1.f) > 0.9f);
    ASSERT(four_v2::wave_warp(0.75f, 1.f) < -0.9f);
}

TEST(warp_zero_is_sine_passthrough)
{
    for (float phase = 0.0f; phase < 1.0f; phase += 0.1f)
        ASSERT_NEAR(four_v2::wave_warp(phase, 0.0f),
                    four_v2::oscillator_sine(phase), 1e-5f);
}

TEST(warp_morphs_through_triangle_saw_and_pulse)
{
    const float triangle = 1.0f / 3.0f;
    const float saw = 2.0f / 3.0f;
    ASSERT_NEAR(four_v2::wave_warp(0.25f, triangle), 1.0f, 0.15f);
    ASSERT_NEAR(four_v2::wave_warp(0.75f, triangle), -1.0f, 0.15f);
    ASSERT(four_v2::wave_warp(0.01f, saw) < -0.5f);
    ASSERT_NEAR(four_v2::wave_warp(0.5f, saw), 0.0f, 0.15f);
    ASSERT(four_v2::wave_warp(0.99f, saw) > 0.5f);
}

TEST(warp_outputs_stay_normalized)
{
    for (int i = 0; i < 100; ++i)
    {
        const float phase = (float)i / 100.0f;
        for (int j = 0; j <= 100; ++j)
        {
            const float warp = (float)j / 100.0f;
            const float output = four_v2::wave_warp(phase, warp);
            ASSERT(output >= -1.001f && output <= 1.001f);
        }
    }
}

TEST(fold_zero_is_passthrough)
{
    ASSERT_NEAR(four_v2::wave_fold(0.5f, 0.0f, 0), 0.5f, 1e-6f);
    ASSERT_NEAR(four_v2::wave_fold(-0.3f, 0.0f, 1), -0.3f, 1e-6f);
    ASSERT_NEAR(four_v2::wave_fold(0.7f, 0.0f, 2), 0.7f, 1e-6f);
}

TEST(fold_is_continuous_as_amount_leaves_zero)
{
    const float inputs[] = {-1.0f, -0.6f, -0.1f, 0.1f, 0.6f, 1.0f};
    for (int type = 0; type <= 2; ++type)
    {
        for (float input : inputs)
        {
            ASSERT_NEAR(four_v2::wave_fold(input, 1e-8f, type),
                        four_v2::wave_fold(input, 0.0f, type), 1e-6f);
            ASSERT_NEAR(four_v2::wave_fold(input, 1e-4f, type),
                        four_v2::wave_fold(input, 0.0f, type), 0.002f);
            // No step where the fade-in hands over to the full fold.
            ASSERT_NEAR(
                four_v2::wave_fold(input, four_v2::FOLD_FADE_IN * 0.9999f, type),
                four_v2::wave_fold(input, four_v2::FOLD_FADE_IN, type), 1e-4f);
        }
    }
}

TEST(fold_above_fade_in_is_unchanged)
{
    ASSERT_NEAR(four_v2::wave_fold(-1.0f, 0.5f, 2),
                four_v2::soft_clip(-3.0f), 0.f);
    ASSERT_NEAR(four_v2::wave_fold(-0.4f, 0.25f, 1),
                four_v2::fold_asymmetric(-0.8f), 0.f);
    ASSERT_NEAR(four_v2::wave_fold(0.7f, 1.0f, 0),
                four_v2::fold_symmetric(3.5f), 0.f);
}

TEST(fold_symmetric_stays_bounded)
{
    for (float input = -1.0f; input <= 1.0f; input += 0.1f)
    {
        const float output = four_v2::wave_fold(input, 1.0f, 0);
        ASSERT(output >= -1.01f && output <= 1.01f);
    }
}

TEST(fold_asymmetric_stays_bounded)
{
    for (float input = -1.0f; input <= 1.0f; input += 0.1f)
    {
        const float output = four_v2::wave_fold(input, 1.0f, 1);
        ASSERT(output >= -1.01f && output <= 1.01f);
    }
}

TEST(fold_soft_clip_stays_bounded)
{
    for (float input = -1.0f; input <= 1.0f; input += 0.1f)
    {
        const float output = four_v2::wave_fold(input, 1.0f, 2);
        ASSERT(output >= -1.01f && output <= 1.01f);
    }
}

TEST(fold_type_is_clamped_to_the_supported_range)
{
    ASSERT_NEAR(four_v2::wave_fold(0.8f, 0.5f, -1),
                four_v2::wave_fold(0.8f, 0.5f, 0), 1e-6f);
    ASSERT_NEAR(four_v2::wave_fold(0.8f, 0.5f, 3),
                four_v2::wave_fold(0.8f, 0.5f, 2), 1e-6f);
}

TEST(feedback_bounds_are_preserved)
{
    ASSERT_NEAR(four_v2::calc_feedback(0.5f, 0.0f), 0.0f, 1e-6f);
    const float positive = four_v2::calc_feedback(0.8f, 1.0f);
    ASSERT(positive > 0.0f && positive <= 1.0f);
    const float negative = four_v2::calc_feedback(-0.8f, 1.0f);
    ASSERT(negative < 0.0f && negative >= -1.0f);
    const float extreme = four_v2::calc_feedback(10.0f, 1.0f);
    ASSERT(extreme >= -1.0f && extreme <= 1.0f);
}

TEST(algorithm_five_fans_operator_four_to_three_destinations)
{
    float out[4] = {0.f, 0.f, 0.f, 0.5f};
    float level[4] = {1.f, 1.f, 1.f, 0.8f};
    const four_v2::Algorithm& a = four_v2::ALGORITHMS[4];
    ASSERT_NEAR(four_v2::gather_modulation(0, out, level, 1.f, a), 0.4f, 1e-6f);
    ASSERT_NEAR(four_v2::gather_modulation(1, out, level, 1.f, a), 0.4f, 1e-6f);
    ASSERT_NEAR(four_v2::gather_modulation(2, out, level, 1.f, a), 0.4f, 1e-6f);
    ASSERT_NEAR(four_v2::gather_modulation(3, out, level, 1.f, a), 0.0f, 1e-6f);
}

TEST(carriers_sum_raw_without_normalisation)
{
    float out[4] = {0.5f, 0.5f, 0.5f, 0.5f};
    float level[4] = {1.f, 1.f, 1.f, 1.f};
    ASSERT_NEAR(four_v2::sum_carriers(
        out, level, four_v2::ALGORITHMS[6]), 2.f, 1e-6f);
}

TEST(downsample_2x_averages_the_two_samples)
{
    ASSERT_NEAR(four_v2::downsample_2x(0.8f, 0.6f), 0.7f, 1e-6f);
}

TEST(polyblep_corrects_both_cycle_edges)
{
    const float dt = 440.0f / 48000.0f;
    ASSERT(fabsf(four_v2::polyblep(0.001f, dt)) > 0.0f);
    ASSERT(fabsf(four_v2::polyblep(0.999f, dt)) > 0.0f);
    ASSERT_NEAR(four_v2::polyblep(0.5f, dt), 0.0f, 1e-6f);
}

TEST(polyblep_saw_reduces_the_reset_jump)
{
    const float dt = 440.0f / 48000.0f;
    const float raw = four_v2::waveform_saw(0.999f) -
                      four_v2::waveform_saw(0.001f);
    const float corrected = four_v2::waveform_saw_blep(0.999f, dt) -
                            four_v2::waveform_saw_blep(0.001f, dt);
    ASSERT(fabsf(raw) > 1.5f);
    ASSERT(fabsf(corrected) < fabsf(raw));
}

TEST(wave_warp_blep_preserves_bitwise_boundary_interpolation)
{
    using namespace four_v2;
    const float dt = 0.017f;
    const float a = 1.f / 3.f, b = 2.f / 3.f;
    // The exact endpoints belong to the preceding segment. Do not simplify
    // x + 1 * (y - x) to y: the rounded results can differ.
    const float warps[] = {0.f, nextafterf(0.f, 1.f), nextafterf(a, 0.f), a,
                           nextafterf(a, 1.f), nextafterf(b, 0.f), b,
                           nextafterf(b, 1.f), nextafterf(1.f, 0.f), 1.f};
    for (int i = 0; i < 257; ++i) {
        const float phase = i / 257.f;
        const float sine = oscillator_sine(phase);
        const float tri = waveform_triangle(phase);
        const float saw = waveform_saw_blep(phase, dt);
        const float pulse = waveform_pulse_blep(phase, dt);
        for (int j = 0; j < 10; ++j) {
            const float w = warps[j];
            const float expected = j == 0 ? sine :
                j <= 3 ? sine + (w * 3.f) * (tri - sine) :
                j <= 6 ? tri + ((w - a) * 3.f) * (saw - tri) :
                         saw + ((w - b) * 3.f) * (pulse - saw);
            const float actual = wave_warp_blep(phase, w, dt);
            ASSERT(memcmp(&expected, &actual, sizeof(float)) == 0);
        }
    }
}

TEST(wave_warp_blep_keeps_landmarks_and_corrects_edges)
{
    const float dt = 440.0f / 48000.0f;
    ASSERT_NEAR(four_v2::wave_warp_blep(0.25f, 0.0f, dt), 1.0f, 1e-5f);
    ASSERT(four_v2::wave_warp_blep(0.99f, 2.0f / 3.0f, dt) > 0.5f);
    ASSERT(fabsf(four_v2::wave_warp_blep(0.001f, 1.0f, dt) -
                 four_v2::wave_warp(0.001f, 1.0f)) > 0.0f);
}

TEST(dc_blocker_removes_dc_and_passes_ac)
{
    four_v2::DCBlocker dc;
    float output = 0.0f;
    for (int i = 0; i < 10000; ++i)
        output = dc.process(1.0f);
    ASSERT(fabsf(output) < 0.01f);

    four_v2::DCBlocker ac;
    float max_output = 0.0f;
    for (int i = 0; i < 2000; ++i)
    {
        const float input = sinf((float)i * 440.0f / 48000.0f * 6.283185f);
        const float sample = ac.process(input);
        if (i > 500 && fabsf(sample) > max_output)
            max_output = fabsf(sample);
    }
    ASSERT(max_output > 0.9f);
}

TEST(flush_denormal_handles_tiny_values)
{
    float zero = 0.0f;
    four_v2::flush_denormal(zero);
    ASSERT_NEAR(zero, 0.0f, 0.0f);

    float tiny = 1e-20f;
    four_v2::flush_denormal(tiny);
    ASSERT_NEAR(tiny, 0.0f, 0.0f);

    float normal = 0.5f;
    four_v2::flush_denormal(normal);
    ASSERT_NEAR(normal, 0.5f, 0.0f);
}

int main()
{
    printf("Four V2 DSP tests:\n");
    run_additive_modulation_has_conventional_sensitivity_and_clipping();
    run_additive_modulation_bounded_sweep();
    run_modulation_normalization_is_identity_when_input_is_disconnected();
    run_modulation_normalization_is_identity_when_attenuverter_is_zero();
    run_modulation_normalization_is_identity_when_excursion_fits_unit_range();
    run_modulation_normalization_expands_the_upper_bound();
    run_modulation_normalization_expands_the_lower_bound();
    run_modulation_normalization_expands_both_bounds();
    run_negative_attenuverter_reverses_phase_without_changing_excursion();
    run_sampled_sine_remains_affine_without_clipped_plateaus();
    run_modulation_normalization_sanitizes_non_finite_values();
    run_modulation_normalization_clamps_voltages_beyond_rack_range();
    run_oscillator_sine_landmarks();
    run_phase_advance_wraps();
    run_frequency_helpers_preserve_v1_behavior();
    run_warp_landmarks_are_preserved();
    run_warp_zero_is_sine_passthrough();
    run_warp_morphs_through_triangle_saw_and_pulse();
    run_warp_outputs_stay_normalized();
    run_fold_zero_is_passthrough();
    run_fold_is_continuous_as_amount_leaves_zero();
    run_fold_above_fade_in_is_unchanged();
    run_fold_symmetric_stays_bounded();
    run_fold_asymmetric_stays_bounded();
    run_fold_soft_clip_stays_bounded();
    run_fold_type_is_clamped_to_the_supported_range();
    run_feedback_bounds_are_preserved();
    run_algorithm_five_fans_operator_four_to_three_destinations();
    run_carriers_sum_raw_without_normalisation();
    run_downsample_2x_averages_the_two_samples();
    run_polyblep_corrects_both_cycle_edges();
    run_polyblep_saw_reduces_the_reset_jump();
    run_wave_warp_blep_preserves_bitwise_boundary_interpolation();
    run_wave_warp_blep_keeps_landmarks_and_corrects_edges();
    run_dc_blocker_removes_dc_and_passes_ac();
    run_flush_denormal_handles_tiny_values();
    printf("\n%d/%d tests passed.\n", tests_passed, tests_run);
    return 0;
}
