#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace ui
{
struct Theme
{
    juce::String name;
    juce::Colour background, panel, panelEdge, text, textDim;
    juce::Colour accent;      // knob values, selected buttons, the strike point
    juce::Colour onAccent;    // text on an accent fill
    juce::Colour accent2;     // the object drawing, body labels
    juce::Colour spectrum;    // exciter spectrum curve
    juce::Colour live;        // modes ringing right now
    juce::Colour track;       // unfilled part of a knob
    juce::Colour knobBody;    // centre disc of a knob
    juce::Colour pointer;     // knob pointer dot
    float buttonRadius;       // large = pill-shaped buttons
    float panelRadius;
    juce::String titleFont;   // a font that ships with Windows; empty = default
};

inline const std::vector<Theme>& getThemes()
{
    using C = juce::Colour;
    static const std::vector<Theme> themes {
        { "Porcelain",
          C (0xffe9e4db), C (0xfff7f4ee), C (0xffd2cabd), C (0xff1e1c19), C (0xff5f594f),
          C (0xffc9430f), C (0xffffffff), C (0xff2d6aab), C (0xff2d6aab), C (0xff2d6aab),
          C (0xffdcd4c6), C (0xffffffff), C (0xff1e1c19), 15.0f, 16.0f, "Bahnschrift" },
        { "Porcelain Dark",
          C (0xff1b1916), C (0xff24211d), C (0xff3a352f), C (0xfff2ede4), C (0xffaca498),
          C (0xffff7a3d), C (0xff1b1916), C (0xff79b0e8), C (0xff79b0e8), C (0xff79b0e8),
          C (0xff3b3631), C (0xff302c27), C (0xfff2ede4), 15.0f, 16.0f, "Bahnschrift" },
        { "Ebony & Copper",
          C (0xff111213), C (0xff1a1b1d), C (0xff33353a), C (0xffeeedea), C (0xffa6a49f),
          C (0xffe08a4f), C (0xff111213), C (0xff7fc1b5), C (0xff7fc1b5), C (0xfff0b27a),
          C (0xff2b2c30), C (0xff202124), C (0xffeeedea), 6.0f, 10.0f, "Georgia" },
    };
    return themes;
}

//==============================================================================
// Flat look: no gradients or shadows. Knobs are a filled wedge on a ring with a centre
// disc and a pointer dot.
class MPLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MPLookAndFeel() { setTheme (getThemes().front()); }

    const Theme& getTheme() const noexcept { return theme; }

    void setTheme (const Theme& t)
    {
        theme = t;
        setColour (juce::ResizableWindow::backgroundColourId, t.background);
        setColour (juce::Label::textColourId, t.text);
        setColour (juce::Slider::textBoxTextColourId, t.textDim);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, t.accent.withAlpha (0.4f));
        setColour (juce::Slider::rotarySliderFillColourId, t.accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, t.track);
        setColour (juce::TextButton::buttonColourId, t.panel);
        setColour (juce::TextButton::buttonOnColourId, t.accent);
        setColour (juce::TextButton::textColourOffId, t.text);
        setColour (juce::TextButton::textColourOnId, t.onAccent);
        setColour (juce::ComboBox::backgroundColourId, t.panel);
        setColour (juce::ComboBox::textColourId, t.text);
        setColour (juce::ComboBox::outlineColourId, t.panelEdge);
        setColour (juce::ComboBox::arrowColourId, t.textDim);
        setColour (juce::PopupMenu::backgroundColourId, t.panel);
        setColour (juce::PopupMenu::textColourId, t.text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accent);
        setColour (juce::PopupMenu::highlightedTextColourId, t.onAccent);
        setColour (juce::ToggleButton::textColourId, t.text);
        setColour (juce::ToggleButton::tickColourId, t.accent);
        setColour (juce::ToggleButton::tickDisabledColourId, t.textDim);
        setColour (juce::TextEditor::backgroundColourId, t.panel);
        setColour (juce::TextEditor::textColourId, t.text);
        setColour (juce::TextEditor::highlightColourId, t.accent.withAlpha (0.4f));
        setColour (juce::TextEditor::outlineColourId, t.panelEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, t.accent);
        setColour (juce::CaretComponent::caretColourId, t.accent);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const auto disc = [centre] (float r) { return juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre); };
        const float angle = startAngle + pos * (endAngle - startAngle);

        g.setColour (theme.track);
        g.fillEllipse (disc (radius));

        if (pos > 0.002f)
        {
            juce::Path wedge;
            wedge.addPieSegment (disc (radius), startAngle, angle, 0.0f);
            g.setColour (theme.accent);
            g.fillPath (wedge);
        }

        g.setColour (theme.knobBody);
        g.fillEllipse (disc (radius * 0.667f));

        const float dotR = juce::jmax (2.5f, radius * 0.096f);
        g.setColour (theme.pointer);
        g.fillEllipse (juce::Rectangle<float> (dotR * 2.0f, dotR * 2.0f)
                           .withCentre (centre.getPointOnCircumference (radius * 0.407f, angle)));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& background,
                               bool highlighted, bool down) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const float corner = juce::jmin (theme.buttonRadius, bounds.getHeight() * 0.5f);
        const bool joinLeft = button.isConnectedOnLeft(), joinRight = button.isConnectedOnRight();

        juce::Path shape;
        shape.addRoundedRectangle (bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(), corner, corner,
                                   ! joinLeft, ! joinRight, ! joinLeft, ! joinRight);

        auto fill = background;
        if (! button.getToggleState() && (highlighted || down))
            fill = theme.panelEdge.withAlpha (down ? 0.9f : 0.55f);
        g.setColour (fill);
        g.fillPath (shape);
        g.setColour (theme.panelEdge);
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    }

    // Bar sliders (the engine strip's level, pan and note): a flat track with the value
    // filled from the left (from the centre for sliders marked "bipolar"). Sliders marked
    // "plain" get no fill.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearBar)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minPos, maxPos, style, slider);
            return;
        }

        const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
        const float corner = juce::jmin (theme.buttonRadius, r.getHeight() * 0.5f);
        g.setColour (theme.track);
        g.fillRoundedRectangle (r, corner);

        if (! slider.getProperties().contains ("plain"))
        {
            const bool bipolar = slider.getProperties().contains ("bipolar");
            const float from = bipolar ? (float) slider.getPositionOfValue (0.0) : r.getX();
            juce::Path clip;
            clip.addRoundedRectangle (r, corner);
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (clip);
            g.setColour (theme.accent.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (from, sliderPos), r.getY(),
                                                                    juce::jmax (from, sliderPos), r.getBottom()));
        }
    }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* label = LookAndFeel_V4::createSliderTextBox (slider);
        if (slider.getSliderStyle() == juce::Slider::LinearBar)
        {
            label->setFont (juce::Font (juce::FontOptions (12.0f)).boldened());
            label->setColour (juce::Label::textColourId, theme.text);
        }
        return label;
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::Font (juce::FontOptions (juce::jmin (13.0f, buttonHeight * 0.5f))).boldened();
    }

private:
    Theme theme;
};
} // namespace ui
