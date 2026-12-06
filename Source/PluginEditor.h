#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/EngineStrip.h"
#include "ui/Knob.h"
#include "ui/ModeDisplay.h"
#include "ui/ObjectView.h"
#include "ui/Theme.h"

// The editor shows one engine at a time (picked in the engine strip); every knob, button
// and view below the strip follows the selected engine.
class MaterialPercussionEditor : public juce::AudioProcessorEditor,
                                 public juce::FileDragAndDropTarget,
                                 private juce::Timer
{
public:
    explicit MaterialPercussionEditor (MaterialPercussionProcessor&);
    ~MaterialPercussionEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Dropping a sound file captures it into the engine it lands on (or the selected one).
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    struct Section
    {
        juce::String title;
        std::vector<ui::Knob*> knobs;
        juce::Rectangle<int> header;
        int headerReserve = 0; // pixels at the right of the header taken by controls
    };

    // A combo box that refreshes its items just before it opens (for the kit list).
    struct KitBox : public juce::ComboBox
    {
        std::function<void()> beforePopup;
        void showPopup() override
        {
            if (beforePopup != nullptr)
                beforePopup();
            juce::ComboBox::showPopup();
        }
    };

    void timerCallback() override;
    void applyTheme (int index);
    void selectEngine (int engine, bool play);
    void playEngine (int engine);
    void setChoice (const char* base, int index);
    void strikeAt (float position);
    juce::String currentHint() const;
    ui::Knob* addKnob (Section& section, const char* base, const char* name, const char* hint, bool global = false);
    void layoutSection (Section& section, juce::Rectangle<int> area);
    juce::OwnedArray<juce::TextButton> makeSegmented (const juce::StringArray& names, std::function<void (int)> onPick);
    void chooseCaptureFile();
    juce::String engineParamId (const char* base) const { return ids::engineId (selectedEngine, base); }

    // Kits
    void refreshKitList();
    void kitChosen();
    void saveKitAs();
    void writeKit (const juce::String& name);
    void deleteCurrentKit();
    juce::File currentUserKitFile() const;

    MaterialPercussionProcessor& proc;
    ui::MPLookAndFeel lnf; // declared before the components so it outlives them
    int selectedEngine = 0;

    juce::OwnedArray<juce::TextButton> modelButtons, exciterButtons;
    juce::ComboBox themeBox, bodyBox;
    KitBox kitBox;
    juce::TextButton saveKitButton { "Save kit" };
    juce::Array<juce::File> userKitFiles;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> bodyAttachment;
    ui::EngineStrip engineStrip;
    ui::ObjectView objectView;
    ui::ModeDisplay modeDisplay;

    juce::OwnedArray<ui::Knob> knobs;
    std::vector<std::pair<ui::Knob*, const char*>> engineKnobs; // knobs that follow the selected engine
    Section objectSection { "OBJECT" }, exciterSection { "EXCITER" }, nonlinearSection { "NONLINEAR" },
            bodySection { "BODY" }, outputSection { "OUTPUT" };
    ui::Knob* shapeKnob = nullptr;
    ui::Knob* hardnessKnob = nullptr;
    ui::Knob* colorKnob = nullptr;
    ui::Knob* lengthKnob = nullptr;
    ui::Knob* bounceKnob = nullptr;
    ui::Knob* noiseKnob = nullptr;
    ui::Knob* decayKnob = nullptr;
    ui::Knob* dampingKnob = nullptr;
    ui::Knob* positionKnob = nullptr;

    juce::TextButton loadButton { "Load sound..." };
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::shared_ptr<const mp::CaptureData> displayCapture; // keeps displayParams' capture alive

    juce::Rectangle<int> headerArea, engineBarArea;

    mp::ModeSet displayModes, displayBodyModes;
    mp::ModeParams displayParams, displayBodyParams;
    bool displayBodyOn = false, haveDisplayModes = false;
    std::array<float, mp::kMaxModes> shownLevels {};
    std::array<float, mp::Voice::kBodyModes> shownBodyLevels {};
    std::array<float, ids::kNumEngines> shownEngineLevels {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MaterialPercussionEditor)
};
