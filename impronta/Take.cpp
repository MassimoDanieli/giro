#include "Take.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace giro::impronta {

Take::Take(const Sequence& seq, double sr, double delay, int seconds)
    : inputRate(sr), latency(delay), musicBeats(seq.totalBeats) {
    if (!(sr >= 8000 && sr <= 384000) || seconds < 1 || seconds > 900 || !std::isfinite(delay)
        || seq.rangeStart < 0 || seq.rangeBeats <= 0 || seq.totalBeats <= 0
        || size_t(seq.rangeStart) + size_t(seq.rangeBeats) > seq.slots.size())
        throw std::invalid_argument("Invalid Impronta input");
    stride = int(sr / 8000.0);
    rate = sr / stride;
    samples.resize(size_t(std::ceil(seconds * rate)));
    grid.assign(seq.slots.begin() + seq.rangeStart, seq.slots.begin() + seq.rangeStart + seq.rangeBeats);
    ticks.resize(size_t(std::min(seconds * 6, musicBeats)) + 1);
    ticks[0] = seq.countInBeats; // first absolute beat to capture, replaced by its time
}

void Take::append(const float* a, const float* b, int source, int n, double begin, double end) {
    if (!a || n <= 0 || !(end > begin) || full()) return;
    // The engine supplies the exact span it rendered. Interpolate every crossing inside the block.
    while (tickCount < ticks.size() && ticks[tickCount] < end) {
        const double beat = ticks[tickCount];
        ticks[tickCount++] = duration() + (pending + n * (beat - begin) / (end - begin)) / inputRate + latency;
        if (tickCount < ticks.size()) ticks[tickCount] = beat + 1;
    }
    for (int i = 0; i < n && !full(); ++i) {
        const float x = !b || source == 0 ? a[i] : source == 1 ? b[i] : (a[i] + b[i]) * 0.5f;
        sum += std::isfinite(x) ? std::clamp(x, -1.f, 1.f) : 0.f;
        if (++pending == stride) {
            samples[used++] = sum / float(stride);
            pending = 0;
            sum = 0;
        }
    }
}

namespace {
// YIN cumulative-mean normalised difference, with sub-sample refinement.
// Require a stable bass period and a pitch within 42 cents of a semitone.
int pitch(const float* x, int n, double sr) {
    const int maxLag = int(std::ceil(sr / 28.0)), length = n - maxLag;
    if (length < int(sr * .036)) return -1;
    double energy = 0;
    for (int j = 0; j < length; ++j) energy += x[j] * x[j];
    if (energy < 1.e-6 * length) return -1;
    std::vector<double> diff(size_t(maxLag + 1), 1.0);
    double total = 0;
    for (int lag = 1; lag <= maxLag; ++lag) {
        double d = 0;
        for (int j = 0; j < length; ++j) {
            const double v = x[j] - x[j + lag];
            d += v * v;
        }
        total += d;
        if (total > 1.e-12) diff[size_t(lag)] = d * lag / total;
    }
    auto minimum = [&](int lag) {
        const auto k = size_t(lag);
        const double curvature = diff[k-1] + diff[k+1] - 2.0 * diff[k];
        const double delta = curvature > 0 ? .5 * (diff[k-1] - diff[k+1]) / curvature : 0.;
        return std::pair<double,double>{lag + delta, diff[k] - .5 * curvature * delta * delta};
    };
    int best = -1;
    for (int i = int(sr / 780); i < maxLag; ++i) {
        const auto k = size_t(i);
        if (diff[k] >= .19 || diff[k] > diff[k-1] || diff[k] > diff[k+1]) continue;
        if (best < 0) best = i;
        // A strong second harmonic can give a small minimum at half the true period.
        // Compare fitted minima. On high notes the integer-period error alone can mimic a subharmonic.
        if (std::abs(i - 2 * best) <= 2) {
            const auto error = minimum(best).second;
            if (error > .015 && minimum(i).second < .22 * error) best = i;
        }
        if (i > 2 * best + 2) break;
    }
    if (best < 1) return -1;
    const double period = minimum(best).first;
    const double note = 69 + 12 * std::log2(sr / period / 440.);
    return note >= 22.58 && note <= 78.42 && std::abs(note - std::round(note)) <= .42
           ? int(std::round(note)) : -1;
}

// Detect a rise in short-term energy relative to the preceding 24 ms.
// Without a distinct attack we can still report pitch, but never invent a timing value.
int attack(const std::vector<float>& audio, int begin, int end, int hop) {
    auto power = [&](int start, int size) {
        double v = 0;
        for (int i = std::max(start, 0); i < start + size; ++i) v += audio[size_t(i)] * audio[size_t(i)];
        return v / size;
    };
    double strongest = 0;
    int found = -1;
    for (int i = begin; i + 8 * hop <= end; i += hop) {
        const double prev = power(i - 8*hop, 8*hop), next = power(i, 8*hop);
        if (next < 4.e-6 || next < 2.6 * prev) continue;
        const double rise = next - 2.6 * prev;
        if (rise > strongest) { strongest = rise; found = i; }
    }
    if (found < 0) return -1;
    const double floor = power(found, 8*hop) * .08;
    int i = std::max(0, found - 3*hop);
    while (i < found + 6*hop && power(i, hop) < floor) i += hop;
    return i;
}
}

std::vector<Observation> Take::transcribe() const {
    std::vector<Observation> result;
    int lastPitch = -1;
    for (size_t i = 0; i < tickCount && i < size_t(musicBeats); ++i) {
        const double at = ticks[i];
        const double beat = i+1 < tickCount ? ticks[i+1]-at : (i ? at-ticks[i-1] : .5);
        const double margin = std::min(.15, beat * .32);
        if (at + .1 > duration() || beat <= 0) break;
        if (at < -.15) continue;
        const auto& slot = grid[i % grid.size()];
        Observation obs{int(i / grid.size()) + 1, slot.barIndex+1, slot.beatInBar+1, slot.symbol};
        obs.seconds = std::max(0.,at);
        const int hit = attack(samples, int(std::max(0., at-margin)*rate),
                               std::min(int(used), int((at + margin + .024)*rate)), int(.003*rate));
        const double start = hit < 0 ? obs.seconds : hit / rate;
        const int frame = int(.095 * rate);
        auto detect = [&](double offset) {
            const int pos = int((start + offset) * rate);
            return pos >= 0 && pos + frame <= int(used) ? pitch(samples.data()+pos, frame, rate) : -1;
        };
        const int first = detect(.022), second = detect(std::min(.078, beat * .25));
        // A tied note with no new attack is not another quarter note.
        if (first >= 0 && first == second && (hit >= 0 || first != lastPitch)) {
            obs.midi = first;
            obs.timed = hit >= 0;
            if (obs.timed) obs.offsetMs = int(std::lround(1000 * (start-at)));
        }
        lastPitch = second;
        result.push_back(std::move(obs));
    }
    return result;
}

void Take::play(float* out, int n, double from, double until, double outRate, double& pos) const {
    for (int i = 0; i < n; ++i, pos += 1.0/outRate) {
        const double p = pos * rate;
        if (pos < from || pos >= until || p < 0 || p+1 >= double(used)) { out[i] = 0; continue; }
        const auto j = size_t(p);
        const auto fade = float(std::min({1., (pos-from)*120, (until-pos)*120}));
        out[i] = fade * (samples[j] + float(p-j)*(samples[j+1]-samples[j]));
    }
}
} // namespace giro::impronta
