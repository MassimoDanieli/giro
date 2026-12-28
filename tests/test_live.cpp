// Offline test of the live bass path: device buffer -> Radice -> sum with the accompaniment.
#include "../app/LiveBass.h"
#include <cmath>
#include <cstdio>

static int fails = 0;
static void check(bool c, const char* what) { std::printf("%s %s\n", c ? "ok  " : "FAIL", what); if (!c) fails++; }

/// Feeds a 110 Hz input at `in` level, with a constant accompaniment, and returns output level and peak.
struct Result { double rms, peak; };
static Result run(LiveBass& live, int block, double in, float backing, int inputs = 2, double sr = 48000) {
    juce::AudioBuffer<float> dev(2, block);
    double sum = 0, peak = 0; int counted = 0; long n = 0;
    const int blocks = (int)(sr / block) + 1;
    for (int b = 0; b < blocks; b++) {
        dev.clear();
        for (int i = 0; i < block; i++, n++)
            for (int c = 0; c < inputs; c++) dev.setSample(c, i, (float)(in * std::sin(juce::MathConstants<double>::twoPi * 110.0 * (double)n / sr)));
        juce::AudioSourceChannelInfo info(&dev, 0, block);
        live.captureInput(info);
        for (int c = 0; c < 2; c++) for (int i = 0; i < block; i++) dev.setSample(c, i, backing);   // what Engine does: overwrites the buffer
        live.mixInto(info, 93.0);
        for (int i = 0; i < block; i++) {
            const double x = dev.getSample(0, i);
            peak = juce::jmax(peak, std::abs(x));
            if (!std::isfinite(x)) return {INFINITY, INFINITY};
            if (b > blocks / 2) { sum += (x - backing) * (x - backing); counted++; }
        }
    }
    return {std::sqrt(sum / juce::jmax(1, counted)), peak};
}

static void set(LowlineProcessor& p, const char* id, float v) { auto* x = p.state.getParameter(id); x->setValueNotifyingHost(x->convertTo0to1(v)); }

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    auto tmp = juce::File::createTempFile("giro-midi");
    LowlineProcessor::settingsOverride() = tmp;          // never touch the user's Radice settings
    {
        LiveBass live;
        live.prepare(256, 48000, 2);
        auto off = run(live, 256, 0.3, 0.1f);
        check(off.rms < 1e-6, "off: the input is never heard");
        check(std::abs(off.peak - 0.1) < 1e-6, "off: the accompaniment is untouched");

        live.setEnabled(true);
        juce::AudioBuffer<float> channels(2, 260);
        channels.clear();
        channels.setSample(1, 4, 0.25f);
        set(live.rig, "source", 1);
        live.captureInput(juce::AudioSourceChannelInfo(&channels, 4, 256));
        check(live.sourceIndex() == 1 && live.dry(0)[0] == 0 && live.dry(1)[0] == 0.25f, "Impronta: dry input, offset and Radice channel");
        set(live.rig, "source", 0);
        auto on = run(live, 256, 0.2, 0.0f);
        check(on.rms > 0.01, "on: the bass is heard through the rig");
        check(run(live, 256, 0.0, 0.1f).rms < 0.001, "on, not playing: accompaniment passes clean");
        check(run(live, 256, 0.9, 0.9f).peak <= 0.981, "loud bass + loud accompaniment does not clip");

        run(live, 256, 0.0, 0.0f);
        live.prepare(256, 48000, 1);
        auto mono = run(live, 256, 0.2, 0.0f, 1);
        check(std::abs(mono.rms / on.rms - 1) < 0.05, "a single input is as loud as two");

        check(run(live, 1024, 0.2, 0.0f, 1).rms > 0.01, "blocks larger than announced");
        live.prepare(128, 44100, 2);
        check(run(live, 128, 0.2, 0.0f, 2, 44100).rms > 0.01, "sample rate change");
        live.prepare(128, 44100, 0);
        check(run(live, 128, 0.2, 0.0f, 2, 44100).rms < 0.001, "no input channel: silence");

        set(live.rig, "sync", 1); set(live.rig, "hostSync", 1);
        live.prepare(256, 48000, 2);
        run(live, 256, 0.1, 0.0f);
        check(live.rig.usingHostTempo && std::abs(live.rig.effectiveTempo - 93.0f) < 0.01f, "the delay follows Giro's tempo");

        set(live.rig, "bass", 7.0f);
        const auto saved = live.saveRig();
        LiveBass other;
        other.loadRig(saved);
        check(std::abs(other.rig.state.getRawParameterValue("bass")->load() - 7.0f) < 0.05f, "the rig is restored");
        other.loadRig(""); other.loadRig("not a rig"); other.loadRig(saved.substring(0, saved.length() / 2));
        check(std::abs(other.rig.state.getRawParameterValue("bass")->load() - 7.0f) < 0.05f, "a damaged saved rig is ignored");

        std::unique_ptr<juce::AudioProcessorEditor> ed(other.rig.createEditorIfNeeded());
        check(ed != nullptr && ed->getWidth() > 300, "Radice's window opens");
    }
    tmp.deleteRecursively();
    if (fails) { std::printf("%d FAILURES\n", fails); return 1; }
    std::printf("LIVE OK\n"); return 0;
}
