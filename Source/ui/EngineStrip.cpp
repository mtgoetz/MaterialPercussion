#include "EngineStrip.h"

#include "Params.h"

namespace ui
{
EngineCell::EngineCell (juce::AudioProcessorValueTreeState& state, int engineIndex)
    : engine (engineIndex)
{
    theme = getThemes().front();

    auto setupBar = [this] (juce::Slider& s, bool plain)
    {
        s.setSliderStyle (juce::Slider::LinearBar);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 0, 0);
        s.setVelocityBasedMode (false);
        s.setSliderSnapsToMousePosition (false); // drag to change; a click doesn't jump
        if (plain)
            s.getProperties().set ("plain", true);
        addAndMakeVisible (s);
    };
    setupBar (note, true);
    setupBar (levelSlider, false);
    setupBar (pan, false);

    auto id = [engineIndex] (const char* base) { return ids::engineId (engineIndex, base); };
    noteAttachment = std::make_unique<SliderAttachment> (state, id (ids::note), note);
    levelAttachment = std::make_unique<SliderAttachment> (state, id (ids::level), levelSlider);
    panAttachment = std::make_unique<SliderAttachment> (state, id (ids::pan), pan);
    levelSlider.setDoubleClickReturnValue (true, 0.0);
    pan.setDoubleClickReturnValue (true, 0.0);
    pan.getProperties().set ("bipolar", true);

    for (auto* b : { &mute, &solo, &ownOut })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (b);
    }
    mute.setConnectedEdges (juce::Button::ConnectedOnRight);
    solo.setConnectedEdges (juce::Button::ConnectedOnLeft);
    muteAttachment = std::make_unique<ButtonAttachment> (state, id (ids::mute), mute);
    soloAttachment = std::make_unique<ButtonAttachment> (state, id (ids::solo), solo);
    outAttachment = std::make_unique<ButtonAttachment> (state, id (ids::ownOut), ownOut);

    nameEditor.setFont (juce::Font (juce::FontOptions (13.0f)).boldened());
    nameEditor.onReturnKey = [this] { finishRename (true); };
    nameEditor.onEscapeKey = [this] { finishRename (false); };
    nameEditor.onFocusLost = [this] { finishRename (true); };
    addChildComponent (nameEditor);
}

void EngineCell::setTheme (const Theme& t)
{
    theme = t;
    repaint();
}

void EngineCell::update (const juce::String& newName, bool newSelected, float newLevel)
{
    if (newName != name || newSelected != selected || std::abs (newLevel - level) > 0.01f)
    {
        name = newName;
        selected = newSelected;
        level = newLevel;
        repaint();
    }
}

juce::String EngineCell::getHint() const
{
    if (note.isMouseOverOrDragging()) return "Note:  the MIDI note that plays this engine (drag to change; C1 = Drum Rack pad 1)";
    if (levelSlider.isMouseOverOrDragging()) return "Level:  this engine's volume (double-click for 0 dB)";
    if (pan.isMouseOverOrDragging()) return "Pan:  left / right (double-click to centre)";
    if (mute.isMouseOver()) return "Mute:  silence this engine";
    if (solo.isMouseOver()) return "Solo:  hear only the soloed engines";
    if (ownOut.isMouseOver()) return "Own out:  send this engine to its own stereo output instead of the main mix (enable the output in your host)";
    if (isMouseOver (false)) return "Click to select and play this engine; double-click its name to rename it";
    return {};
}

juce::Rectangle<int> EngineCell::nameArea() const
{
    return getLocalBounds().reduced (8, 6).removeFromTop (20).withTrimmedRight (48);
}

void EngineCell::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const float corner = juce::jmin (theme.panelRadius, 12.0f);

    g.setColour (theme.panel);
    g.fillRoundedRectangle (bounds, corner);
    if (level > 0.0f)
    {
        g.setColour (theme.accent.withAlpha (juce::jlimit (0.0f, 0.3f, level * 0.5f)));
        g.fillRoundedRectangle (bounds, corner);
    }
    g.setColour (selected ? theme.accent : theme.panelEdge);
    g.drawRoundedRectangle (bounds, corner, selected ? 2.0f : 1.0f);

    auto area = nameArea();
    g.setFont (juce::Font (juce::FontOptions (12.0f)).boldened());
    g.setColour (selected ? theme.accent : theme.textDim);
    g.drawText (juce::String (engine + 1), area.removeFromLeft (14), juce::Justification::centredLeft);
    if (! nameEditor.isVisible())
    {
        g.setFont (juce::Font (juce::FontOptions (13.0f)).boldened());
        g.setColour (theme.text);
        g.drawFittedText (name, area, juce::Justification::centredLeft, 1, 0.8f);
    }
}

void EngineCell::resized()
{
    auto b = getLocalBounds().reduced (8, 6);
    auto row1 = b.removeFromTop (20);
    note.setBounds (row1.removeFromRight (44));
    b.removeFromTop (4);
    auto row2 = b.removeFromTop (20);
    pan.setBounds (row2.removeFromRight (52));
    row2.removeFromRight (4);
    levelSlider.setBounds (row2);
    b.removeFromTop (4);
    auto row3 = b.removeFromTop (20);
    mute.setBounds (row3.removeFromLeft (26));
    solo.setBounds (row3.removeFromLeft (26));
    row3.removeFromLeft (6);
    ownOut.setBounds (row3);
    nameEditor.setBounds (nameArea().withTrimmedLeft (14));
}

void EngineCell::mouseDown (const juce::MouseEvent&)
{
    if (onSelect != nullptr)
        onSelect (engine);
}

void EngineCell::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! nameArea().contains (e.getPosition()))
        return;
    nameEditor.setColour (juce::TextEditor::backgroundColourId, theme.background);
    nameEditor.setColour (juce::TextEditor::textColourId, theme.text);
    nameEditor.setText (name, false);
    nameEditor.setVisible (true);
    nameEditor.selectAll();
    nameEditor.grabKeyboardFocus();
    repaint();
}

void EngineCell::finishRename (bool keep)
{
    if (! nameEditor.isVisible())
        return;
    nameEditor.setVisible (false);
    const auto text = nameEditor.getText().trim();
    if (keep && text.isNotEmpty() && onRename != nullptr)
        onRename (engine, text);
    repaint();
}

//==============================================================================
EngineStrip::EngineStrip (juce::AudioProcessorValueTreeState& state)
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& cell = cells[(size_t) e];
        cell = std::make_unique<EngineCell> (state, e);
        cell->onSelect = [this] (int i) { if (onSelect != nullptr) onSelect (i); };
        cell->onRename = [this] (int i, const juce::String& n) { if (onRename != nullptr) onRename (i, n); };
        addAndMakeVisible (*cell);
    }
}

void EngineStrip::setTheme (const Theme& t)
{
    for (auto& c : cells)
        c->setTheme (t);
}

void EngineStrip::update (const std::array<juce::String, kNumEngines>& names, int selected, const std::array<float, kNumEngines>& levels)
{
    for (int e = 0; e < kNumEngines; ++e)
        cells[(size_t) e]->update (names[(size_t) e], e == selected, levels[(size_t) e]);
}

int EngineStrip::engineAt (juce::Point<int> p) const
{
    for (int e = 0; e < kNumEngines; ++e)
        if (cells[(size_t) e]->getBounds().contains (p))
            return e;
    return -1;
}

juce::String EngineStrip::getHint() const
{
    for (const auto& c : cells)
        if (auto h = c->getHint(); h.isNotEmpty())
            return h;
    return {};
}

void EngineStrip::resized()
{
    constexpr int gap = 8;
    auto b = getLocalBounds();
    const int w = (b.getWidth() - gap * (kNumEngines - 1)) / kNumEngines;
    for (auto& c : cells)
    {
        c->setBounds (b.removeFromLeft (w));
        b.removeFromLeft (gap);
    }
}
} // namespace ui
