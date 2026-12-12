#pragma once

struct Case {
    int id, rate, voices, frames;
};

inline Case caseFor(int id, int rate, int voices) {
    return {id, rate, voices, rate};
}
