#include "LiveBass.h"

LiveBass::LiveBass() {
    source = rig.state.getRawParameterValue("source");
    rig.setPlayHead(this);
    midiIn.reset(44100);
}

LiveBass::~LiveBass() { rig.setPlayHead(nullptr); }

void LiveBass::prepare(int blockSize, double sampleRate, int inputs) {
    numInputs = inputs;
    live.setSize(2, blockSize);
    midiIn.reset(sampleRate);
    limiter.prepare(sampleRate);
    rig.setPlayConfigDetails(2, 2, sampleRate, blockSize);
    rig.prepareToPlay(sampleRate, blockSize);
}

void LiveBass::captureInput(const juce::AudioSourceChannelInfo& info) {
    live.setSize(2, info.numSamples, false, false, true);
    const int available = juce::jmin(numInputs, info.buffer->getNumChannels());
    for (int c = 0; c < 2; c++) {
        if (available > 0) live.copyFrom(c, 0, *info.buffer, juce::jmin(c, available - 1), info.startSample, info.numSamples);
        else live.clear(c, 0, info.numSamples);
    }
}

void LiveBass::mixInto(const juce::AudioSourceChannelInfo& info, double bpm) {
    midi.clear();
    midiIn.removeNextBlockOfMessages(midi, info.numSamples);
    if (!enabled.load()) return;
    tempo = bpm;
    rig.processBlock(live, midi);
    const int outs = juce::jmin(2, info.buffer->getNumChannels());
    for (int c = 0; c < outs; c++) info.buffer->addFrom(c, info.startSample, live, c, 0, info.numSamples);
    if (outs == 0) return;
    float* l = info.buffer->getWritePointer(0, info.startSample);
    float* r = outs > 1 ? info.buffer->getWritePointer(1, info.startSample) : nullptr;
    for (int i = 0; i < info.numSamples; i++) {
        float mono = l[i];
        limiter.tick(l[i], r ? r[i] : mono);
    }
}

juce::Optional<juce::AudioPlayHead::PositionInfo> LiveBass::getPosition() const {
    PositionInfo p;
    p.setBpm(tempo);
    return p;
}

juce::String LiveBass::saveRig() {
    juce::MemoryBlock state;
    rig.getStateInformation(state);
    return state.toBase64Encoding();
}

void LiveBass::loadRig(const juce::String& saved) {
    juce::MemoryBlock state;
    if (saved.isNotEmpty() && state.fromBase64Encoding(saved)) rig.setStateInformation(state.getData(), (int)state.getSize());
}
