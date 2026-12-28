#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <Processor.h>   // Radice
#include <atomic>

/// The player's own bass: audio input -> Radice rig -> added to Giro's accompaniment.
/// Audio thread, once per block: captureInput(), then the accompaniment is rendered over the
/// buffer, then mixInto().
class LiveBass : private juce::AudioPlayHead {
public:
    LiveBass();
    ~LiveBass() override;

    /// `inputs`: active input channels of the device (a single one feeds both sides of the rig).
    void prepare(int blockSize, double sampleRate, int inputs);
    void captureInput(const juce::AudioSourceChannelInfo& info);
    void mixInto(const juce::AudioSourceChannelInfo& info, double bpm);

    // Valid after captureInput and before mixInto. Use the same input as Radice.
    const float* dry(int ch) const { return numInputs > ch ? live.getReadPointer(ch) : nullptr; }
    int sourceIndex() const { return source ? int(source->load()) : 0; }

    void setEnabled(bool on) { enabled = on; }
    bool isEnabled() const { return enabled.load(); }

    juce::String saveRig();                       // base64; captures are stored as file paths
    void loadRig(const juce::String& saved);      // empty or damaged text keeps the current rig

    LowlineProcessor rig;
    juce::MidiMessageCollector midiIn;            // pedals and controllers, for Radice's MIDI map

private:
    juce::Optional<PositionInfo> getPosition() const override;
    std::atomic<bool> enabled{false};
    double tempo = 120;                           // audio thread only
    const std::atomic<float>* source = nullptr;
    int numInputs = 0;
    juce::AudioBuffer<float> live;
    juce::MidiBuffer midi;
    lowline::PeakLimiter limiter;                 // accompaniment + bass can exceed full scale
};
