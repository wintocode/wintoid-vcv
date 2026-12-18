#ifndef WINTOID_FOUR_V2_MODEL_H
#define WINTOID_FOUR_V2_MODEL_H

#include <math.h>
#include <stdio.h>
#include <string>

namespace four_v2 {

static const int OPERATOR_COUNT = 4;
static const int ALGORITHM_COUNT = 16;
static const int RATIO_COUNT = 27;
static const int DEFAULT_RATIO_INDEX = 9;
static const float COARSE_MIN = 0.f;
static constexpr float COARSE_MAX = 14.f;

constexpr float coarse_from_index(int index) {
    return COARSE_MAX * index / (RATIO_COUNT - 1);
}
static constexpr float DEFAULT_COARSE = coarse_from_index(DEFAULT_RATIO_INDEX);

enum FrequencyMode {
    RATIO_MODE = 0,
    FIXED_MODE = 1
};

struct Algorithm {
    bool mod[4][4];
    bool carrier[4];
};

struct Ratio {
    int numerator;
    int denominator;
    const char* label;
};

static const Ratio RATIOS[RATIO_COUNT] = {
    {1,8,"1:8"}, {1,7,"1:7"}, {1,6,"1:6"}, {1,5,"1:5"},
    {1,4,"1:4"}, {1,3,"1:3"}, {1,2,"1:2"}, {2,3,"2:3"},
    {3,4,"3:4"}, {1,1,"1:1"}, {4,3,"4:3"}, {3,2,"3:2"},
    {2,1,"2:1"}, {3,1,"3:1"}, {4,1,"4:1"}, {5,1,"5:1"},
    {6,1,"6:1"}, {7,1,"7:1"}, {8,1,"8:1"}, {9,1,"9:1"},
    {10,1,"10:1"}, {11,1,"11:1"}, {12,1,"12:1"}, {13,1,"13:1"},
    {14,1,"14:1"}, {15,1,"15:1"}, {16,1,"16:1"}
};

static const Algorithm ALGORITHMS[ALGORITHM_COUNT] = {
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

inline float finite_or(float value, float fallback) {
    return isfinite(value) ? value : fallback;
}

inline int clamp_mode(float value) {
    value = finite_or(value, (float)RATIO_MODE);
    return value >= 0.5f ? FIXED_MODE : RATIO_MODE;
}

inline int algorithm_index(float value) {
    value = finite_or(value, 1.f);
    value = fmaxf(1.f, fminf((float)ALGORITHM_COUNT, value));
    return (int)floorf(value + 0.5f) - 1;
}

inline float coarse_fallback(int mode) {
    return mode == FIXED_MODE ? 5.f : DEFAULT_COARSE;
}

inline int ratio_index(float coarse) {
    coarse = finite_or(coarse, DEFAULT_COARSE);
    coarse = fmaxf(COARSE_MIN, fminf(COARSE_MAX, coarse));
    return (int)floorf(coarse * (RATIO_COUNT - 1) / COARSE_MAX + 0.5f);
}

inline float legacy_ratio_coarse(float coarse) {
    // The original 15 ratios are now positions 0–14 in reverse order.
    coarse = fmaxf(0.f, fminf(14.f, finite_or(coarse, 5.f)));
    return coarse_from_index(14 - (int)floorf(coarse + 0.5f));
}

inline float ratio_value(float coarse) {
    const Ratio& ratio = RATIOS[ratio_index(coarse)];
    return (float)ratio.numerator / (float)ratio.denominator;
}

inline const char* ratio_label(float coarse) {
    return RATIOS[ratio_index(coarse)].label;
}

inline float fixed_hz(float coarse) {
    coarse = finite_or(coarse, coarse_fallback(FIXED_MODE));
    coarse = fmaxf(COARSE_MIN, fminf(COARSE_MAX, coarse));
    return expf(coarse / COARSE_MAX * logf(10000.f));
}

inline float fine_multiplier(float cents) {
    cents = finite_or(cents, 0.f);
    return finite_or(exp2f(cents / 1200.f), 1.f);
}

inline float fixed_frequency(float coarse, float fineCents) {
    return finite_or(fixed_hz(coarse) * fine_multiplier(fineCents), 0.f);
}

// Inverse of fixed_frequency() for a given Fine setting, clamped to Coarse.
inline float coarse_from_fixed_frequency(float hz, float fineCents) {
    hz = finite_or(hz, 1.f) / fine_multiplier(fineCents);
    if (!(hz > 1.f))
        return COARSE_MIN;
    const float coarse = logf(hz) / logf(10000.f) * COARSE_MAX;
    return fmaxf(COARSE_MIN, fminf(COARSE_MAX, coarse));
}

// Coarse position of the table ratio closest (in octaves) to `ratio`.
inline float coarse_from_ratio(float ratio) {
    ratio = finite_or(ratio, 1.f);
    if (!(ratio > 0.f))
        return DEFAULT_COARSE;
    int best = DEFAULT_RATIO_INDEX;
    float bestDistance = INFINITY;
    for (int i = 0; i < RATIO_COUNT; ++i) {
        const float value =
            (float)RATIOS[i].numerator / (float)RATIOS[i].denominator;
        const float distance = fabsf(log2f(ratio / value));
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return coarse_from_index(best);
}

inline std::string frequency_label(float coarse, int mode,
                                   float fineCents = 0.f) {
    char buffer[32];
    if (clamp_mode((float)mode) == RATIO_MODE)
        return std::string(ratio_label(coarse));

    const float hz = fixed_frequency(coarse, fineCents);
    if (hz < 1000.f)
        snprintf(buffer, sizeof(buffer), "%.1f Hz", (double)hz);
    else
        snprintf(buffer, sizeof(buffer), "%.1f kHz", (double)(hz / 1000.f));
    return std::string(buffer);
}

} // namespace four_v2

#endif
