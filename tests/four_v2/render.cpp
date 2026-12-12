#include "drive.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    Case c = caseFor(std::atoi(argv[1]), std::atoi(argv[2]), std::atoi(argv[3]));
    if (c.voices < 1 || c.voices > 16 || c.frames <= 0) return 2;
    Driver d(c);
    FILE* out = std::fopen(argv[4], "wb");
    if (!out) return 1;
    for (int frame = 0; frame < c.frames; ++frame) {
        float samples[16] = {};
        d.step(frame, samples);
        if (std::fwrite(samples, sizeof(float), c.voices, out) != size_t(c.voices)) return 1;
    }
    if (std::fclose(out)) return 1;
    std::printf("%d %d %016llx %u %u %u\n", c.frames, c.voices,
                (unsigned long long)d.inputs.hash, d.folds, d.stages, d.destinations);
}
