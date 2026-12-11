#pragma once

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

namespace wintoid {
namespace text_entry {

// Parsers for the text Rack's parameter field hands back. They accept the
// strings the quantities display, so an unedited field round-trips.

inline const char* skip_space(const char* p)
{
    while (*p && std::isspace(static_cast<unsigned char>(*p)))
        ++p;
    return p;
}

inline bool parse_number(const char*& p, float& value)
{
    p = skip_space(p);
    char* end = nullptr;
    value = std::strtof(p, &end);
    if (end == p || !std::isfinite(value))
        return false;
    p = end;
    return true;
}

inline std::string lower_trimmed(const char* p)
{
    p = skip_space(p);
    std::string rest;
    for (; *p; ++p)
        rest += static_cast<char>(
            std::tolower(static_cast<unsigned char>(*p)));
    while (!rest.empty()
           && std::isspace(static_cast<unsigned char>(rest.back())))
        rest.pop_back();
    return rest;
}

// Frequency text for a parameter field. Rack pre-fills the field with this
// string, so it must survive being typed back: five significant figures keep
// the round trip within 0.1 cent (a one-decimal "1.0 kHz" for 1049 Hz would
// retune by 83 cents).
inline std::string format_frequency_hz(float hz)
{
    char buffer[32];
    if (fabsf(hz) >= 1000.f)
        snprintf(buffer, sizeof(buffer), "%.5g kHz", (double)(hz / 1000.f));
    else
        snprintf(buffer, sizeof(buffer), "%.5g Hz", (double)hz);
    return std::string(buffer);
}

// "440", "440 Hz", "2.5k", "2.00 kHz" (units case-insensitive) -> hertz.
inline bool parse_frequency_hz(const std::string& text, float& hz)
{
    const char* p = text.c_str();
    float value = 0.f;
    if (!parse_number(p, value))
        return false;

    const std::string unit = lower_trimmed(p);
    if (unit.empty() || unit == "hz")
        hz = value;
    else if (unit == "k" || unit == "khz")
        hz = value * 1000.f;
    else
        return false;
    return std::isfinite(hz);
}

// Opt-in note entry (A4 = 440 Hz). Numeric frequency parsing stays unchanged.
// Validate by string length so embedded NUL or junk cannot truncate a note.
inline bool parse_note_frequency_hz(const std::string& text, float& hz)
{
    size_t first = 0;
    size_t end = text.size();
    while (first < end && std::isspace(static_cast<unsigned char>(text[first])))
        ++first;
    while (end > first && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    if (first == end)
        return false;

    char letter = text[first++];
    if (letter >= 'a' && letter <= 'g')
        letter -= 'a' - 'A';
    if (letter < 'A' || letter > 'G')
        return false;
    static const int pitchClasses[] = {9, 11, 0, 2, 4, 5, 7}; // A through G
    int pitch = pitchClasses[letter - 'A'];
    if (first < end && text[first] == '#') {
        ++pitch;
        ++first;
    }
    else if (first < end && (text[first] == 'b' || text[first] == 'B')) {
        --pitch;
        ++first;
    }
    bool negative = false;
    if (first < end && (text[first] == '-' || text[first] == '+'))
        negative = text[first++] == '-';
    if (first == end)
        return false;

    // Saturation is a computation guard, not a musical octave restriction.
    // Even after saturation every character must still be a decimal digit.
    int magnitude = 0;
    for (; first < end; ++first) {
        const char c = text[first];
        if (c < '0' || c > '9')
            return false;
        magnitude = magnitude * 10 + (c - '0');
        if (magnitude > 256)
            magnitude = 256;
    }
    if (magnitude == 256) {
        if (!negative)
            return false;
        hz = 0.f;
        return true;
    }
    const int octave = negative ? -magnitude : magnitude;
    const int semitone = 12 * (octave + 1) + pitch;
    const double frequency = 440.0 * std::exp2((semitone - 69) / 12.0);
    if (!std::isfinite(frequency) || frequency > std::numeric_limits<float>::max())
        return false;

    // Handle values below the smallest positive float before narrowing,
    // including rounding to the first subnormal rather than always to zero.
    const float leastPositive = std::numeric_limits<float>::denorm_min() > 0.f
        ? std::numeric_limits<float>::denorm_min() : std::numeric_limits<float>::min();
    hz = frequency < leastPositive
        ? (frequency > static_cast<double>(leastPositive) * 0.5 ? leastPositive : 0.f)
        : static_cast<float>(frequency);
    return true;
}

// "3:2", "1:4", "0.25:1", "1.5" -> positive frequency ratio.
inline bool parse_ratio(const std::string& text, float& ratio)
{
    const char* p = text.c_str();
    float numerator = 0.f;
    if (!parse_number(p, numerator))
        return false;

    float denominator = 1.f;
    p = skip_space(p);
    if (*p == ':') {
        ++p;
        if (!parse_number(p, denominator))
            return false;
    }
    if (!lower_trimmed(p).empty() || numerator <= 0.f || denominator <= 0.f)
        return false;

    ratio = numerator / denominator;
    return std::isfinite(ratio) && ratio > 0.f;
}

} // namespace text_entry
} // namespace wintoid
