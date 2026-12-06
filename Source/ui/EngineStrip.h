#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Theme.h"

#include <array>
#include <functional>
#include <memory>

namespace ui
{
// One engine's cell: its name (double-click to rename), trigger note, level, pan, mute,
// solo and own-output switch. Clicking the cell selects the engine and plays it; it lights
// up while the engine sounds.
class EngineCell : public juce::Component
{
public:
    EngineCell (juce::AudioProcessorValueTreeState& state, int engineIndex);

    std::function<void (int engine)> onSelect;
    std::function<void (int engine, const juce::String& name)> onRename;

    void setTheme (const Theme& t);
    void update (const juce::String& name, bool selected, float level);
    juce::String getHint() const; // what the hovered control does, or empty

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<int> nameArea() const;
    void finishRename (bool keep);

    int engine;
    Theme theme;
    juce::String name;
    bool selected = false;
    float level = 0.0f;

    juce::Slider note, levelSlider, pan;
    juce::TextButton mute { "M" }, solo { "S" }, ownOut { "Own out" };
    juce::TextEditor nameEditor;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> noteAttachment, levelAttachment, panAttachment;
    std::unique_ptr<ButtonAttachment> muteAttachment, soloAttachment, outAttachment;
};

class EngineStrip : public juce::Component
{
public:
    static constexpr int kNumEngines = 6;

    explicit EngineStrip (juce::AudioProcessorValueTreeState& state);

    std::function<void (int engine)> onSelect;
    std::function<void (int engine, const juce::String& name)> onRename;

    void setTheme (const Theme& t);
    void update (const std::array<juce::String, kNumEngines>& names, int selected, const std::array<float, kNumEngines>& levels);
    int engineAt (juce::Point<int> pointInStrip) const; // -1 if none
    juce::String getHint() const;

    void resized() override;

private:
    std::array<std::unique_ptr<EngineCell>, kNumEngines> cells;
};
} // namespace ui
