#pragma once
#include <cmath>
#include <cstdlib>

struct Case {
    int id, rate, voices, frames, algorithm, muted;
    bool legacy;
};

inline Case caseFor(int id, int rate, int voices) {
    int n = std::abs(id);
    return {id, rate, voices, rate*(n>16 ? 8 : 2), n>16 ? 0 : n-1,
            n>16 ? n-17 : -1, id<0};
}

struct Event {
    int stage;
    float t, warp, fold;
    bool history, changed;
    Event(const Case& c, int frame) {
        history = c.muted >= 0;
        stage = history ? 0 : 2*frame/c.rate;
        t = float(frame)/c.rate;
        changed = stage==3;
        warp = history ? .28f : stage==0 ? 0.f : stage==1 ? (2*t-1) : 1.f;
        fold = history ? .35f : stage==0 ? 0.f : stage==1 ? .01f : .65f;
    }
    float signal(int lane, int index) const {
        return std::sin(6.28318530718f*((stage==1 ? 2.f : 173.f)*t + .031f*index + .067f*lane));
    }
    float output(const Case& c, int op) const {
        if (!history) return .6f;
        if (op==c.muted) return t<2.f ? 0.f : .8f;
        return op==0 ? .7f : 0.f;
    }
};
