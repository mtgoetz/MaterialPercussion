#include "PluginEditor.h"

#include "Kits.h"

namespace
{
constexpr int kEditorWidth = 1080;
constexpr int kEditorHeight = 750;
constexpr int kKnobRowHeight = 112;
constexpr float kUiVelocity = 0.85f;

// Kit menu item ids
constexpr int kFactoryKitId = 1;     // + index
constexpr int kUserKitId = 100;      // + index
constexpr int kDeleteKitId = 1000;
constexpr int kOpenFolderId = 1001;
} // namespace

MaterialPercussionEditor::MaterialPercussionEditor (MaterialPercussionProcessor& p)
    : AudioProcessorEditor (&p), proc (p), engineStrip (p.apvts)
{
    setLookAndFeel (&lnf);
    selectedEngine = juce::jlimit (0, ids::kNumEngines - 1, (int) proc.apvts.state.getProperty (ids::selectedEngineProperty, 0));

    // Model and exciter selectors (segmented buttons)
    juce::StringArray modelNames, exciterNames;
    for (int i = 0; i < mp::kNumModels; ++i)
        modelNames.add (mp::getModelInfo ((mp::Model) i).name);
    for (int i = 0; i < mp::kNumExciters; ++i)
        exciterNames.add (mp::getExciterInfo ((mp::ExciterType) i).name);
    modelButtons = makeSegmented (modelNames, [this] (int i) { setChoice (ids::model, i); });
    exciterButtons = makeSegmented (exciterNames, [this] (int i) { setChoice (ids::exciter, i); });

    // Theme picker
    const auto& themes = ui::getThemes();
    for (int i = 0; i < (int) themes.size(); ++i)
        themeBox.addItem (themes[(size_t) i].name, i + 1);
    themeBox.onChange = [this] { applyTheme (themeBox.getSelectedItemIndex()); };
    addAndMakeVisible (themeBox);

    // Kits
    kitBox.beforePopup = [this] { refreshKitList(); };
    kitBox.onChange = [this] { kitChosen(); };
    saveKitButton.onClick = [this] { saveKitAs(); };
    addAndMakeVisible (kitBox);
    addAndMakeVisible (saveKitButton);
    refreshKitList();

    // Engine strip
    engineStrip.onSelect = [this] (int e) { selectEngine (e, true); };
    engineStrip.onRename = [this] (int e, const juce::String& name) { proc.setEngineName (e, name); };
    addAndMakeVisible (engineStrip);

    // Body picker (item ids follow the parameter's choice order)
    bodyBox.addItem ("No body", 1);
    for (int i = 0; i < mp::kNumModels; ++i)
        bodyBox.addItem (juce::String (mp::getModelInfo ((mp::Model) i).name) + " body", i + 2);
    addAndMakeVisible (bodyBox);

    // Visualisation
    objectView.onStrike = [this] (float position) { strikeAt (position); };
    addAndMakeVisible (objectView);
    addAndMakeVisible (modeDisplay);

    // Capture: the Load button sits on top of the object view (shown for the Captured model)
    objectView.onLoadRequest = [this] { chooseCaptureFile(); };
    loadButton.onClick = [this] { chooseCaptureFile(); };
    addChildComponent (loadButton);

    // Object
    addKnob (objectSection, ids::pitch, "Pitch", "Frequency of the lowest mode");
    decayKnob = addKnob (objectSection, ids::decay, "Decay", "How long the object rings");
    dampingKnob = addKnob (objectSection, ids::damping, "Damping", "How much faster high modes die than low ones");
    shapeKnob = addKnob (objectSection, ids::shape, "Shape", "");
    positionKnob = addKnob (objectSection, ids::position, "Position", "Where it is hit: centre (dull) to edge (bright, more modes)");

    // Exciter
    hardnessKnob = addKnob (exciterSection, ids::hardness, "Hardness", "");
    colorKnob = addKnob (exciterSection, ids::color, "Colour", "");
    lengthKnob = addKnob (exciterSection, ids::length, "Length", "How long it keeps bowing / scraping / shaking / feeding back (or hold the key)");
    bounceKnob = addKnob (exciterSection, ids::bounce, "Bounce", "Mallet bounces: one clean hit (left) to a dropped stick rattling to rest");
    noiseKnob = addKnob (exciterSection, ids::noise, "Noise", "Adds noise to the excitation: a scrape on the strike, breath on the bow");
    addKnob (exciterSection, ids::velBright, "Vel Bright", "How much harder hits sound brighter (and softer hits darker), as well as louder");

    // Nonlinear
    addKnob (nonlinearSection, ids::drop, "Pitch Drop", "Pitch jumps up on impact and settles, like a tight drum head");
    addKnob (nonlinearSection, ids::tension, "Tension", "Loud = stiff: pitch bends down as it decays and energy blooms into high modes (gong crash)");
    addKnob (nonlinearSection, ids::rattle, "Rattle", "A loose part buzzing against the object: snare wires, sizzle rivets, a sitar bridge");
    addKnob (nonlinearSection, ids::gap, "Gap", "How far it must move before it buzzes: small = constant buzz, large = only on hard hits");

    // Body
    addKnob (bodySection, ids::bodyTune, "Tune", "Body pitch relative to the object");
    addKnob (bodySection, ids::bodyDecay, "Decay", "How long the body rings");
    addKnob (bodySection, ids::bodyBlend, "Blend", "What gets hit: the object (left), the body (right), or both - a morph between them");
    addKnob (bodySection, ids::bodyCouple, "Couple", "How tightly the two are joined: sympathetic ringing, beating, energy trading");

    // Output
    addKnob (outputSection, ids::width, "Width", "Spreads this engine's upper modes across the stereo field");
    addKnob (outputSection, ids::gain, "Output", "Master output level (all engines)", true);

    const int savedTheme = (int) proc.apvts.state.getProperty (ids::themeProperty, 0);
    const int themeIndex = juce::jlimit (0, (int) themes.size() - 1, savedTheme);
    themeBox.setSelectedItemIndex (themeIndex, juce::dontSendNotification);
    applyTheme (themeIndex);

    selectEngine (selectedEngine, false);
    setSize (kEditorWidth, kEditorHeight);
    timerCallback();
    startTimerHz (30);
}

MaterialPercussionEditor::~MaterialPercussionEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::OwnedArray<juce::TextButton> MaterialPercussionEditor::makeSegmented (const juce::StringArray& names, std::function<void (int)> onPick)
{
    juce::OwnedArray<juce::TextButton> buttons;
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (names[i]));
        int edges = 0;
        if (i > 0) edges |= juce::Button::ConnectedOnLeft;
        if (i < names.size() - 1) edges |= juce::Button::ConnectedOnRight;
        b->setConnectedEdges (edges);
        b->onClick = [onPick, i] { onPick (i); };
        addAndMakeVisible (b);
    }
    return buttons;
}

ui::Knob* MaterialPercussionEditor::addKnob (Section& section, const char* base, const char* name, const char* hint, bool global)
{
    auto* k = knobs.add (new ui::Knob (proc.apvts, global ? juce::String (base) : engineParamId (base), name, hint));
    if (! global)
        engineKnobs.push_back ({ k, base });
    section.knobs.push_back (k);
    addAndMakeVisible (k);
    return k;
}

//==============================================================================
void MaterialPercussionEditor::applyTheme (int index)
{
    const auto& themes = ui::getThemes();
    index = juce::jlimit (0, (int) themes.size() - 1, index);
    const auto& t = themes[(size_t) index];

    lnf.setTheme (t);
    objectView.setTheme (t);
    modeDisplay.setTheme (t);
    engineStrip.setTheme (t);
    proc.apvts.state.setProperty (ids::themeProperty, index, nullptr);

    sendLookAndFeelChange();
    repaint();
}

void MaterialPercussionEditor::selectEngine (int engine, bool play)
{
    selectedEngine = juce::jlimit (0, ids::kNumEngines - 1, engine);
    proc.apvts.state.setProperty (ids::selectedEngineProperty, selectedEngine, nullptr);
    proc.displayEngine.store (selectedEngine);

    for (auto& [knob, base] : engineKnobs)
        knob->attach (proc.apvts, engineParamId (base));
    bodyAttachment.reset();
    bodyAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, engineParamId (ids::bodyModel), bodyBox);

    shownLevels.fill (0.0f);
    shownBodyLevels.fill (0.0f);
    haveDisplayModes = false;

    if (play)
        playEngine (selectedEngine);
    timerCallback();
    repaint();
}

void MaterialPercussionEditor::playEngine (int engine)
{
    const int note = proc.getEngineNote (engine);
    proc.keyboardState.noteOn (1, note, kUiVelocity);
    proc.keyboardState.noteOff (1, note, 0.0f);
}

void MaterialPercussionEditor::setChoice (const char* base, int index)
{
    if (auto* param = proc.apvts.getParameter (engineParamId (base)))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
        param->endChangeGesture();
    }
}

void MaterialPercussionEditor::strikeAt (float position)
{
    if (auto* param = proc.apvts.getParameter (engineParamId (ids::position)))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (position));
        param->endChangeGesture();
    }
    playEngine (selectedEngine);
}

juce::String MaterialPercussionEditor::currentHint() const
{
    const auto& model = mp::getModelInfo (displayParams.model);
    const auto exciterType = (mp::ExciterType) juce::roundToInt (proc.engineParam (selectedEngine, ids::exciter));
    const auto& exciter = mp::getExciterInfo (exciterType);

    if (auto h = engineStrip.getHint(); h.isNotEmpty())
        return h;

    const bool captured = displayParams.model == mp::Model::Captured;
    for (auto* k : knobs)
        if (k->isVisible() && k->isHovered())
        {
            if (k == shapeKnob)    return k->getLabel() + ":  " + model.shapeHint;
            if (k == hardnessKnob) return k->getLabel() + ":  " + exciter.amountHint;
            if (k == colorKnob)    return exciter.colorHint;
            if (k == noiseKnob && exciterType == mp::ExciterType::Sample)
                return "Attack:  how loud the recorded attack is, heard on top of the ringing modes";
            if (captured && k == decayKnob)    return "Decay:  scales the recorded ring times (1 s = as recorded)";
            if (captured && k == dampingKnob)  return "Damping:  high modes ring longer (left) or die faster (right) than recorded; 50% = as recorded";
            if (captured && k == positionKnob) return "Position:  darker (left) or brighter (right) than recorded; 50% = as recorded";
            return k->getLabel() + ":  " + k->hint;
        }

    if (loadButton.isVisible() && loadButton.isMouseOver())
        return "Load sound:  analyse a recording of one hit into modes + attack (or drop a file on an engine)";
    if (kitBox.isMouseOver (true))
        return "Kit:  all six engines at once - pick a factory kit or one of yours";
    if (saveKitButton.isMouseOver())
        return "Save kit:  store all six engines, their names and captured sounds as a kit";

    for (int i = 0; i < modelButtons.size(); ++i)
        if (modelButtons[i]->isMouseOver())
            return juce::String (mp::getModelInfo ((mp::Model) i).name) + ":  " + mp::getModelInfo ((mp::Model) i).blurb;

    for (int i = 0; i < exciterButtons.size(); ++i)
        if (exciterButtons[i]->isMouseOver())
            return juce::String (mp::getExciterInfo ((mp::ExciterType) i).name) + ":  " + mp::getExciterInfo ((mp::ExciterType) i).blurb;

    if (bodyBox.isMouseOver (true))
        return "Body:  a second resonator joined to the object - a drum shell, a soundboard, or something impossible";

    return juce::String (model.blurb);
}

//==============================================================================
void MaterialPercussionEditor::timerCallback()
{
    const int e = selectedEngine;
    displayCapture = proc.getCapture (e);
    const auto params = proc.getModeParams (e, displayCapture.get());
    if (! haveDisplayModes || ! (params == displayParams))
    {
        mp::computeModes (params, displayModes);
        displayParams = params;
    }

    mp::ModeParams bodyParams;
    const bool bodyOn = proc.getBodyParams (e, bodyParams, displayCapture.get());
    if (! haveDisplayModes || bodyOn != displayBodyOn || ! (bodyParams == displayBodyParams))
    {
        mp::computeModes (bodyParams, displayBodyModes);
        displayBodyParams = bodyParams;
        displayBodyOn = bodyOn;
    }
    haveDisplayModes = true;

    float energy = 0.0f;
    for (size_t i = 0; i < shownLevels.size(); ++i)
    {
        const float live = proc.modeLevels[i].exchange (0.0f, std::memory_order_relaxed);
        shownLevels[i] = std::max (live, shownLevels[i] * 0.82f);
        if (shownLevels[i] < 1.0e-4f)
            shownLevels[i] = 0.0f;
        energy = std::max (energy, shownLevels[i]);
    }
    for (size_t i = 0; i < shownBodyLevels.size(); ++i)
    {
        const float live = proc.bodyLevels[i].exchange (0.0f, std::memory_order_relaxed);
        shownBodyLevels[i] = std::max (live, shownBodyLevels[i] * 0.82f);
        if (shownBodyLevels[i] < 1.0e-4f)
            shownBodyLevels[i] = 0.0f;
    }

    // Engine strip: names, selection, and a glow while each engine sounds
    std::array<juce::String, ids::kNumEngines> names;
    for (int i = 0; i < ids::kNumEngines; ++i)
    {
        names[(size_t) i] = proc.getEngineName (i);
        const float live = proc.engineLevels[(size_t) i].exchange (0.0f, std::memory_order_relaxed);
        shownEngineLevels[(size_t) i] = std::max (live, shownEngineLevels[(size_t) i] * 0.8f);
        if (shownEngineLevels[(size_t) i] < 1.0e-3f)
            shownEngineLevels[(size_t) i] = 0.0f;
    }
    engineStrip.update (names, selectedEngine, shownEngineLevels);

    const auto settings = proc.readVoiceSettings (e);
    const auto& exciter = mp::getExciterInfo (settings.exciter);

    ui::ModeDisplay::State state;
    state.modes = &displayModes;
    state.baseHz = settings.pitchHz;
    state.bodyModes = bodyOn ? &displayBodyModes : nullptr;
    state.bodyHz = settings.pitchHz * std::exp2 (settings.bodyTune / 12.0f);
    state.exciter = settings.exciter;
    state.hardness = settings.hardness;
    state.color = settings.color;
    state.liveLevels = shownLevels.data();
    state.bodyLevels = shownBodyLevels.data();
    modeDisplay.setHint (currentHint());
    modeDisplay.update (state);

    objectView.update (params.model, params.shape, params.position, juce::jlimit (0.0f, 1.0f, energy * 2.0f), settings.exciter,
                       bodyOn ? juce::String (mp::getModelInfo (bodyParams.model).name) : juce::String());
    objectView.setCapture (displayCapture, proc.getCaptureMessage (e), proc.isCaptureBusy (e));
    loadButton.setVisible (params.model == mp::Model::Captured);

    for (int i = 0; i < modelButtons.size(); ++i)
        modelButtons[i]->setToggleState (i == (int) params.model, juce::dontSendNotification);
    for (int i = 0; i < exciterButtons.size(); ++i)
        exciterButtons[i]->setToggleState (i == (int) settings.exciter, juce::dontSendNotification);

    // Knobs whose meaning depends on the model / exciter
    shapeKnob->setLabel (mp::getModelInfo (params.model).shapeName);
    hardnessKnob->setLabel (exciter.amountName);
    noiseKnob->setLabel (settings.exciter == mp::ExciterType::Sample ? "Attack" : "Noise");
    lengthKnob->setVisible (exciter.continuous);
    bounceKnob->setVisible (! exciter.continuous);
    colorKnob->setAlpha (settings.exciter == mp::ExciterType::Mallet ? 0.4f : 1.0f);
    for (auto* k : bodySection.knobs)
        k->setAlpha (bodyOn ? 1.0f : 0.4f);

    if (! kitBox.isPopupActive() && kitBox.getText() != proc.getKitName())
        kitBox.setText (proc.getKitName(), juce::dontSendNotification);

    repaint (engineBarArea);
}

//==============================================================================
// Kits

void MaterialPercussionEditor::refreshKitList()
{
    kitBox.clear (juce::dontSendNotification);

    kitBox.addSectionHeading ("Factory kits");
    const auto factory = kits::getFactoryKitNames();
    for (int i = 0; i < factory.size(); ++i)
        kitBox.addItem (factory[i], kFactoryKitId + i);

    userKitFiles = kits::findUserKits();
    kitBox.addSectionHeading ("Your kits");
    if (userKitFiles.isEmpty())
        kitBox.addItem ("(none yet - use Save kit)", kUserKitId - 1);
    kitBox.setItemEnabled (kUserKitId - 1, false);
    for (int i = 0; i < userKitFiles.size(); ++i)
        kitBox.addItem (userKitFiles[i].getFileNameWithoutExtension(), kUserKitId + i);

    kitBox.addSeparator();
    const auto current = currentUserKitFile();
    kitBox.addItem (current.existsAsFile() ? "Delete \"" + current.getFileNameWithoutExtension() + "\"..." : "Delete kit...", kDeleteKitId);
    kitBox.setItemEnabled (kDeleteKitId, current.existsAsFile());
    kitBox.addItem ("Open kits folder", kOpenFolderId);

    kitBox.setText (proc.getKitName(), juce::dontSendNotification);
}

void MaterialPercussionEditor::kitChosen()
{
    const int id = kitBox.getSelectedId();
    const int factoryCount = kits::getFactoryKitNames().size();

    if (id >= kFactoryKitId && id < kFactoryKitId + factoryCount)
        proc.applyKit (kits::makeFactoryKit (id - kFactoryKitId));
    else if (id >= kUserKitId && id < kUserKitId + userKitFiles.size())
    {
        const auto kit = kits::loadKitFile (userKitFiles[id - kUserKitId]);
        if (kit.isValid())
            proc.applyKit (kit);
        else
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Can't load kit")
                                              .withMessage (userKitFiles[id - kUserKitId].getFullPathName() + " could not be read.")
                                              .withButton ("OK").withAssociatedComponent (this), nullptr);
    }
    else if (id == kDeleteKitId)
        deleteCurrentKit();
    else if (id == kOpenFolderId)
        kits::getUserKitFolder().startAsProcess();

    kitBox.setText (proc.getKitName(), juce::dontSendNotification);
}

juce::File MaterialPercussionEditor::currentUserKitFile() const
{
    const auto name = proc.getKitName();
    if (name.isEmpty())
        return {};
    return kits::getUserKitFolder().getChildFile (juce::File::createLegalFileName (name) + kits::fileExtension);
}

void MaterialPercussionEditor::saveKitAs()
{
    const auto current = proc.getKitName();
    const bool isFactory = kits::getFactoryKitNames().contains (current);
    auto* window = new juce::AlertWindow ("Save kit", "Name this kit. It saves all six engines, their names and any captured sounds.",
                                          juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", isFactory || current.isEmpty() ? juce::String ("My kit") : current);
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
    {
        const auto name = window->getTextEditorContents ("name").trim();
        if (result != 1 || name.isEmpty())
            return;

        const auto file = kits::getUserKitFolder().getChildFile (juce::File::createLegalFileName (name) + kits::fileExtension);
        if (! file.existsAsFile())
        {
            writeKit (name);
            return;
        }
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Replace kit?")
                                          .withMessage ("A kit called \"" + name + "\" already exists. Replace it?")
                                          .withButton ("Replace").withButton ("Cancel").withAssociatedComponent (this),
                                      [this, name] (int choice) { if (choice == 1) writeKit (name); });
    }), true);

    // Ready to type a name straight away
    if (auto* editor = window->getTextEditor ("name"))
    {
        editor->grabKeyboardFocus();
        editor->selectAll();
    }
}

void MaterialPercussionEditor::writeKit (const juce::String& name)
{
    const auto file = kits::getUserKitFolder().getChildFile (juce::File::createLegalFileName (name) + kits::fileExtension);
    if (kits::saveKitFile (proc.createKit (name), file))
        proc.apvts.state.setProperty (ids::kitNameProperty, name, nullptr);
    else
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Can't save kit")
                                          .withMessage ("Could not write " + file.getFullPathName())
                                          .withButton ("OK").withAssociatedComponent (this), nullptr);
    refreshKitList();
}

void MaterialPercussionEditor::deleteCurrentKit()
{
    const auto file = currentUserKitFile();
    if (! file.existsAsFile())
        return;
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Delete kit?")
                                      .withMessage ("Move \"" + file.getFileNameWithoutExtension() + "\" to the Recycle Bin? "
                                                    "The sounds loaded now stay as they are.")
                                      .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this),
                                  [this, file] (int choice)
                                  {
                                      if (choice == 1 && file.moveToTrash())
                                          proc.apvts.state.setProperty (ids::kitNameProperty, juce::String(), nullptr);
                                      refreshKitList();
                                  });
}

//==============================================================================
void MaterialPercussionEditor::paint (juce::Graphics& g)
{
    const auto& t = lnf.getTheme();
    g.fillAll (t.background);

    // Title, in the theme's font, shrunk until it fits its space
    auto title = headerArea.withWidth (240).toFloat();
    auto titleFont = [&t] (float size)
    {
        return t.titleFont.isEmpty() ? juce::Font (juce::FontOptions (size)).boldened()
                                     : juce::Font (juce::FontOptions (t.titleFont, size, juce::Font::bold));
    };
    float titleSize = 21.0f;
    while (titleSize > 14.0f && juce::GlyphArrangement::getStringWidth (titleFont (titleSize), "MATERIAL PERCUSSION") > title.getWidth() - 4.0f)
        titleSize -= 0.5f;
    g.setFont (titleFont (titleSize));
    g.setColour (t.accent);
    g.drawText ("MATERIAL", title, juce::Justification::centredLeft);
    const float offset = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "MATERIAL ");
    g.setColour (t.text);
    g.drawText ("PERCUSSION", title.withTrimmedLeft (offset), juce::Justification::centredLeft);

    // "KIT" label before the kit menu
    g.setColour (t.textDim);
    g.setFont (juce::Font (juce::FontOptions (12.0f)).boldened());
    g.drawText ("KIT", kitBox.getBounds().translated (-40, 0).withWidth (34), juce::Justification::centredRight);

    // Engine bar: which engine the controls below belong to
    auto bar = engineBarArea;
    g.setColour (t.accent);
    g.setFont (juce::Font (juce::FontOptions (12.0f)).boldened());
    const auto engineLabel = "ENGINE " + juce::String (selectedEngine + 1);
    g.drawText (engineLabel, bar.removeFromLeft (70), juce::Justification::centredLeft);
    g.setColour (t.text);
    g.setFont (juce::Font (juce::FontOptions (14.0f)).boldened());
    g.drawFittedText (proc.getEngineName (selectedEngine) + "   " + juce::MidiMessage::getMidiNoteName (proc.getEngineNote (selectedEngine), true, true, 3),
                      bar.withRight (modelButtons.getFirst()->getX() - 12), juce::Justification::centredLeft, 1);

    // Section headers
    for (auto* s : { &objectSection, &exciterSection, &nonlinearSection, &bodySection, &outputSection })
    {
        g.setColour (t.textDim);
        g.setFont (juce::Font (juce::FontOptions (12.0f)).boldened());
        g.drawText (s->title, s->header, juce::Justification::centredLeft);
        const float textW = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s->title) + 10.0f;
        g.setColour (t.panelEdge);
        g.drawHorizontalLine (s->header.getCentreY(), (float) s->header.getX() + textW,
                              (float) (s->header.getRight() - s->headerReserve - 8));
    }
}

void MaterialPercussionEditor::layoutSection (Section& section, juce::Rectangle<int> area)
{
    section.header = area.removeFromTop (24).withTrimmedRight (12);
    auto row = area.removeFromTop (kKnobRowHeight).withTrimmedRight (12);

    // Length and Bounce share a slot: only one of them is visible at a time.
    std::vector<ui::Knob*> slots;
    for (auto* k : section.knobs)
        if (k != bounceKnob)
            slots.push_back (k);

    const int w = row.getWidth() / (int) slots.size();
    for (auto* k : slots)
    {
        const auto cell = row.removeFromLeft (w).reduced (6, 0);
        k->setBounds (cell);
        if (k == lengthKnob)
            bounceKnob->setBounds (cell);
    }
}

void MaterialPercussionEditor::resized()
{
    auto b = getLocalBounds().reduced (16);

    // Header: title, kit menu + save, theme
    headerArea = b.removeFromTop (40);
    auto header = headerArea;
    themeBox.setBounds (header.removeFromRight (140).withSizeKeepingCentre (140, 28));
    header.removeFromLeft (240);
    auto kitArea = header.withSizeKeepingCentre (juce::jmin (header.getWidth() - 20, 380), 28).withTrimmedLeft (40);
    saveKitButton.setBounds (kitArea.removeFromRight (84));
    kitArea.removeFromRight (8);
    kitBox.setBounds (kitArea);

    b.removeFromTop (10);
    engineStrip.setBounds (b.removeFromTop (84));
    b.removeFromTop (10);

    // Engine bar: name of the selected engine, its model buttons
    engineBarArea = b.removeFromTop (30);
    auto buttons = engineBarArea.withLeft (engineBarArea.getRight() - mp::kNumModels * 72);
    const int buttonWidth = buttons.getWidth() / mp::kNumModels;
    for (auto* button : modelButtons)
        button->setBounds (buttons.removeFromLeft (buttonWidth));

    b.removeFromTop (8);
    auto views = b.removeFromTop (244);
    objectView.setBounds (views.removeFromLeft (340));
    loadButton.setBounds (objectView.getRight() - 12 - 104, objectView.getY() + 7, 104, 22);
    views.removeFromLeft (10);
    modeDisplay.setBounds (views);
    b.removeFromTop (12);

    // Row 1: object (5 knobs) | exciter (5 knobs + selector)
    auto row1 = b.removeFromTop (24 + kKnobRowHeight);
    const int unit1 = row1.getWidth() / 10;
    layoutSection (objectSection, row1.removeFromLeft (unit1 * 5));
    layoutSection (exciterSection, row1);

    exciterSection.headerReserve = juce::jmin (exciterSection.header.getWidth() - 80, 6 * 64);
    auto exButtons = exciterSection.header.withLeft (exciterSection.header.getRight() - exciterSection.headerReserve).reduced (0, 1);
    const int exWidth = exButtons.getWidth() / mp::kNumExciters;
    for (auto* button : exciterButtons)
        button->setBounds (exButtons.removeFromLeft (exWidth));

    b.removeFromTop (8);

    // Row 2: nonlinear (4) | body (4 + picker) | output (2)
    auto row2 = b.removeFromTop (24 + kKnobRowHeight);
    const int unit2 = row2.getWidth() / 10;
    layoutSection (nonlinearSection, row2.removeFromLeft (unit2 * 4));
    layoutSection (bodySection, row2.removeFromLeft (unit2 * 4));
    layoutSection (outputSection, row2);

    bodySection.headerReserve = 150;
    bodyBox.setBounds (bodySection.header.withLeft (bodySection.header.getRight() - 150).reduced (0, 1));
}

//==============================================================================
void MaterialPercussionEditor::chooseCaptureFile()
{
    const int engine = selectedEngine;
    fileChooser = std::make_unique<juce::FileChooser> ("Capture a sound: pick a recording of a single hit",
                                                       juce::File(), MaterialPercussionProcessor::getCaptureWildcard());
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, engine] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();
                                  if (file.existsAsFile())
                                  {
                                      if (auto* param = proc.apvts.getParameter (ids::engineId (engine, ids::model)))
                                          param->setValueNotifyingHost (param->convertTo0to1 ((float) mp::Model::Captured));
                                      proc.loadCaptureFile (engine, file);
                                  }
                              });
}

bool MaterialPercussionEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension (MaterialPercussionProcessor::getCaptureWildcard().removeCharacters ("*")))
            return true;
    return false;
}

void MaterialPercussionEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    objectView.setDropHighlight (true);
}

void MaterialPercussionEditor::fileDragExit (const juce::StringArray&)
{
    objectView.setDropHighlight (false);
}

void MaterialPercussionEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    objectView.setDropHighlight (false);

    // Dropped on an engine's cell: that engine; anywhere else: the selected one.
    const int onCell = engineStrip.engineAt (engineStrip.getLocalPoint (this, juce::Point<int> (x, y)));
    const int engine = onCell >= 0 ? onCell : selectedEngine;

    for (const auto& f : files)
    {
        const juce::File file (f);
        if (file.hasFileExtension (MaterialPercussionProcessor::getCaptureWildcard().removeCharacters ("*")))
        {
            if (auto* param = proc.apvts.getParameter (ids::engineId (engine, ids::model)))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) mp::Model::Captured));
            proc.loadCaptureFile (engine, file);
            if (engine != selectedEngine)
                selectEngine (engine, false);
            return;
        }
    }
}
