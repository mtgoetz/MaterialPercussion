#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Params.h"
#include "dsp/Capture.h"
#include "dsp/Voice.h"

#include <array>
#include <atomic>
#include <memory>

// Six independent sound engines (one per trigger note, like Drum Rack pads), each with
// its own object, exciter, body, capture and mixer strip. Kits save and load all six.
class MaterialPercussionProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    static constexpr int kNumEngines = ids::kNumEngines;
    static constexpr int kVoicesPerEngine = 1; // one object per engine: a new hit adds to the ringing one

    MaterialPercussionProcessor();
    ~MaterialPercussionProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Shared with the editor
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // lets the UI trigger hits

    // Peak amplitude of each mode of the engine shown in the editor since the UI last
    // read it (UI exchanges with 0), and each engine's output peak for the strip.
    std::atomic<int> displayEngine { 0 };
    std::array<std::atomic<float>, mp::kMaxModes> modeLevels {};
    std::array<std::atomic<float>, mp::Voice::kBodyModes> bodyLevels {};
    std::array<std::atomic<float>, kNumEngines> engineLevels {};

    // `capture` is what the Captured model reads its modes from: pass getCapture(e).get()
    // from the message thread (and keep the shared_ptr alive while using the result).
    mp::ModeParams getModeParams (int engine, const mp::CaptureData* capture) const noexcept;
    bool getBodyParams (int engine, mp::ModeParams& out, const mp::CaptureData* capture) const noexcept; // false when off
    mp::VoiceSettings readVoiceSettings (int engine) const noexcept;
    float engineParam (int engine, const char* base) const noexcept;
    int getEngineNote (int engine) const noexcept;

    juce::String getEngineName (int engine) const;
    void setEngineName (int engine, const juce::String& name);

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    //==============================================================================
    // Capture: a sound file is analysed on a background thread; the result becomes that
    // engine's Captured model (its modes) and Sample exciter (its residual attack).
    void loadCaptureFile (int engine, const juce::File& file);
    std::shared_ptr<const mp::CaptureData> getCapture (int engine) const;
    bool isCaptureBusy (int engine) const;
    juce::String getCaptureMessage (int engine) const; // progress or last error
    static juce::String getCaptureWildcard();

    //==============================================================================
    // Kits: all six engines (parameters, names, captures) as one ValueTree.
    juce::ValueTree createKit (const juce::String& name) const;
    void applyKit (const juce::ValueTree& kit);   // message thread
    juce::String getKitName() const;

private:
    struct EngineParams
    {
        std::array<std::atomic<float>*, ids::engineParams.size()> values {};
        float get (const char* base) const noexcept;
    };

    struct Engine
    {
        EngineParams params;
        std::array<mp::Voice, kVoicesPerEngine> voices;
        mp::ModeSet modeSet, bodyModeSet;
        mp::ModeParams lastModeParams, lastBodyParams;
        bool lastBodyOn = false;
        int modeSetVersion = 0, bodyModeSetVersion = 0;
        mp::RenderContext context;
        juce::AudioBuffer<float> scratch;
        juce::SmoothedValue<float> gainL { 1.0f }, gainR { 1.0f };

        // Capture hand-off. The message thread owns uiCapture and posts new data to
        // pendingCapture; the audio thread swaps it into audioCapture without allocating
        // or freeing (the old one comes back through pendingCapture and is freed later,
        // on the message thread).
        std::shared_ptr<const mp::CaptureData> uiCapture, pendingCapture, audioCapture;
        bool pendingCaptureChanged = false;

        // Background analysis results
        std::shared_ptr<mp::CaptureData> loadedCapture;
        juce::String loadMessage;
        bool loadBusy = false;
    };

    static BusesProperties makeBuses();
    void handleAsyncUpdate() override;
    void installCapture (int engine, std::shared_ptr<mp::CaptureData> data, bool setKnobs);
    void setParameter (const juce::String& id, float value);
    void updateEngine (int engine) noexcept;
    std::pair<float, float> mixerGains (int engine) const noexcept;
    void handleMidi (const juce::MidiMessage& message) noexcept;
    void noteOn (int note, float velocity) noexcept;
    void renderEngines (int start, int numSamples) noexcept;
    void publishLevels() noexcept;
    static juce::ValueTree captureToTree (const mp::CaptureData& data);
    static std::shared_ptr<mp::CaptureData> captureFromTree (const juce::ValueTree& tree);
    static void upgradeOldState (juce::ValueTree& state);

    std::array<Engine, kNumEngines> engines;
    std::atomic<float>* masterGainParam = nullptr;
    juce::SmoothedValue<float> outputGain { 1.0f };

    mutable juce::CriticalSection uiCaptureLock;
    juce::SpinLock captureSwapLock;
    std::atomic<int> nextCaptureId { 1 };

    juce::ThreadPool loader { 1 };
    std::atomic<bool> cancelLoad { false };
    std::array<std::atomic<int>, kNumEngines> loadGeneration {}; // a newer load supersedes an older one
    mutable juce::CriticalSection loadLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MaterialPercussionProcessor)
};
