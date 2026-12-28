#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../impronta/History.h"
#include <future>

class ImprontaPanel final : public juce::Component {
public:
    ImprontaPanel(juce::AudioDeviceManager&, std::string archiveFile);
    std::function<void(bool)> onRecord;
    std::function<bool()> canPreview;

    // UI thread
    void open();
    // The returned interval is zero based and inclusive, like SequenceSpec.
    std::pair<int,int> drillBars() const;
    juce::String goal() const;
    bool begin(const giro::Sequence&, const juce::String& key, bool drill, double sampleRate, double latency);
    void finish();
    bool poll();
    bool recording() const { return active; }
    bool analysing() const { return job.valid(); }
    bool needsStop() const { return interrupted.load(); }
    void notifyUser(juce::String);
    void stopPreview();
    void paint(juce::Graphics&) override;
    void resized() override;

    // Called with the device callback lock held. No disk access, allocation or pitch analysis.
    void deviceChanged();
    bool process(const float* left, const float* right, int source, bool live, double before, double after,
                 const juce::AudioSourceChannelInfo&, double rate);
private:
    juce::AudioDeviceManager& manager;
    const std::string archivePath;
    std::unique_ptr<giro::impronta::Take> take;
    std::future<std::vector<giro::impronta::Observation>> job; // destroyed before take
    std::atomic<bool> interrupted{false};
    bool active = false, replay = false;
    double from = 0, until = 0, position = 0;

    giro::impronta::Session session;
    giro::impronta::Stats stats;
    giro::impronta::Focus focus;
    giro::impronta::History history;
    std::int64_t stamp = 0;
    bool weekly = false, armed = false, dirty = false;
    juce::String dbError, notice;
    juce::TextButton recent{"Sessione"}, weeks{"7 giorni"}, record{"Registra giro"}, drill{"Esercizio  x 4"};
    juce::TextButton backBeat{"<"}, forwardBeat{">"};
    juce::TextButton clear{"Cancella dati"}, hear{"Ascolta"}, next{"Altro esempio"};
    juce::TextEditor report;
    juce::Label location, instruction, status, latencyLabel;
    juce::Slider cursor, correction;
    juce::ComboBox note;
    void refresh(bool selectExample);
    void selectBeat();
    void readHistory();
    void store();
    void listen();
    void updateStatus();
};
