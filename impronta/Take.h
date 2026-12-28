#pragma once
#include "../core/patterns.h"
#include <vector>

namespace giro::impronta {

// One observation per quarter. Missing pitches break phrases. Never fill them from the chart.
struct Observation {
    int chorus = 0, bar = 0, beat = 0; // 1-based
    std::string chord;
    int midi = -1, offsetMs = 0;
    bool timed = false;
    double seconds = 0;
};

struct Session {
    std::string key;
    bool drill = false;
    int seconds = 0;
    std::vector<Observation> notes;
};

// Message thread constructs and owns the take. The callback only writes into fixed storage.
// At 48 kHz: 8 kHz mono, ~29 MB maximum for fifteen minutes.
class Take {
public:
    Take(const Sequence&, double sampleRate, double latencySeconds, int limitSeconds = 900);
    void append(const float* first, const float* second, int source, int n, double beginBeat, double endBeat);
    bool full() const { return used >= samples.size(); }
    double duration() const { return double(used) / rate; }
    std::vector<Observation> transcribe() const;
    // Overwrite an output block with a short, faded excerpt, resampling if the device changed.
    void play(float* output, int n, double from, double until, double outRate, double& position) const;
private:
    double inputRate, rate, latency;
    int stride, pending = 0;
    float sum = 0;
    std::vector<float> samples;
    size_t used = 0;
    std::vector<double> ticks;
    size_t tickCount = 0;
    std::vector<BeatSlot> grid;
    int musicBeats;
};
} // namespace giro::impronta
