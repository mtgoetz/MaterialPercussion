#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Kits.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstring>

namespace
{
constexpr const char* kCaptureTag = "Capture"; // a captured sound, in the saved state or a kit

juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
float percentValue (const juce::String& t) { return t.getFloatValue() / 100.0f; }

juce::String hzText (float v, int)
{
    return v < 1000.0f ? juce::String (v, 1) + " Hz" : juce::String (v / 1000.0f, 2) + " kHz";
}
float hzValue (const juce::String& t)
{
    const float v = t.getFloatValue();
    return t.containsIgnoreCase ("k") ? v * 1000.0f : v;
}

juce::String secondsText (float v, int)
{
    return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
}
float secondsValue (const juce::String& t)
{
    const float v = t.getFloatValue();
    return t.containsIgnoreCase ("ms") ? v / 1000.0f : v;
}

juce::String dbText (float v, int) { return v <= -47.9f ? juce::String ("-inf dB") : juce::String (v, 1) + " dB"; }

juce::String semitoneText (float v, int)
{
    return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " st";
}

juce::String colorText (float v, int)
{
    if (v < 0.47f) return "Dark " + juce::String (juce::roundToInt ((0.47f - v) / 0.47f * 100.0f)) + "%";
    if (v > 0.53f) return "Bright " + juce::String (juce::roundToInt ((v - 0.53f) / 0.47f * 100.0f)) + "%";
    return "Neutral";
}

juce::String panText (float v, int)
{
    const int p = juce::roundToInt (v * 100.0f);
    return p == 0 ? juce::String ("C") : (p < 0 ? "L" + juce::String (-p) : "R" + juce::String (p));
}
float panValue (const juce::String& t)
{
    const float v = t.retainCharacters ("0123456789.").getFloatValue() / 100.0f;
    return t.containsIgnoreCase ("L") ? -v : v;
}

juce::String noteText (int n, int) { return juce::MidiMessage::getMidiNoteName (n, true, true, 3); }

// Transparent below the knee, smoothly saturating to a ceiling of 1.0 above it.
inline float softClip (float x) noexcept
{
    constexpr float knee = 0.8f;
    const float a = std::abs (x);
    if (a <= knee)
        return x;
    const float y = knee + (1.0f - knee) * std::tanh ((a - knee) / (1.0f - knee));
    return std::copysign (y, x);
}

// Only the Captured model looks at the capture, so other models don't recompute when it changes.
void attachCapture (mp::ModeParams& p, const mp::CaptureData* capture) noexcept
{
    const bool use = p.model == mp::Model::Captured && capture != nullptr;
    p.capture = use ? &capture->modes : nullptr;
    p.captureId = use ? capture->id : 0;
}

int baseIndex (const char* base) noexcept
{
    for (size_t i = 0; i < ids::engineParams.size(); ++i)
        if (ids::engineParams[i] == base || std::strcmp (ids::engineParams[i], base) == 0)
            return (int) i;
    jassertfalse;
    return -1;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout MaterialPercussionProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray modelNames, bodyNames { "Off" }, exciterNames;
    for (int i = 0; i < mp::kNumModels; ++i)
    {
        modelNames.add (mp::getModelInfo ((mp::Model) i).name);
        bodyNames.add (mp::getModelInfo ((mp::Model) i).name);
    }
    for (int i = 0; i < mp::kNumExciters; ++i)
        exciterNames.add (mp::getExciterInfo ((mp::ExciterType) i).name);

    for (int e = 0; e < kNumEngines; ++e)
    {
        const String prefix = String (e + 1) + " ";
        auto group = std::make_unique<AudioProcessorParameterGroup> ("engine" + String (e + 1), "Engine " + String (e + 1), " | ");
        auto id = [e] (const char* base) { return ParameterID { ids::engineId (e, base), 1 }; };

        auto addPercent = [&] (const char* base, const char* name, float defaultValue)
        {
            group->addChild (std::make_unique<AudioParameterFloat> (
                id (base), prefix + name, NormalisableRange<float> (0.0f, 1.0f), defaultValue,
                AudioParameterFloatAttributes().withStringFromValueFunction (percentText).withValueFromStringFunction (percentValue)));
        };
        auto addSeconds = [&] (const char* base, const char* name, float lo, float hi, float centre, float defaultValue)
        {
            NormalisableRange<float> range (lo, hi);
            range.setSkewForCentre (centre);
            group->addChild (std::make_unique<AudioParameterFloat> (
                id (base), prefix + name, range, defaultValue,
                AudioParameterFloatAttributes().withStringFromValueFunction (secondsText).withValueFromStringFunction (secondsValue)));
        };

        // --- Object
        group->addChild (std::make_unique<AudioParameterChoice> (id (ids::model), prefix + "Model", modelNames, 0));
        NormalisableRange<float> pitchRange (20.0f, 2000.0f);
        pitchRange.setSkewForCentre (200.0f);
        group->addChild (std::make_unique<AudioParameterFloat> (
            id (ids::pitch), prefix + "Pitch", pitchRange, 120.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (hzText).withValueFromStringFunction (hzValue)));
        addSeconds (ids::decay, "Decay", 0.05f, 10.0f, 1.0f, 1.0f);
        addPercent (ids::damping, "Damping", 0.5f);
        addPercent (ids::shape, "Shape", 0.0f);
        addPercent (ids::position, "Position", 0.3f);

        // --- Exciter
        group->addChild (std::make_unique<AudioParameterChoice> (id (ids::exciter), prefix + "Exciter", exciterNames, 0));
        addPercent (ids::hardness, "Hardness", 0.5f);
        group->addChild (std::make_unique<AudioParameterFloat> (
            id (ids::color), prefix + "Colour", NormalisableRange<float> (0.0f, 1.0f), 0.5f,
            AudioParameterFloatAttributes().withStringFromValueFunction (colorText)));
        addSeconds (ids::length, "Length", 0.02f, 8.0f, 0.6f, 1.0f);
        addPercent (ids::bounce, "Bounce", 0.0f);
        addPercent (ids::noise, "Noise", 0.0f);
        addPercent (ids::velBright, "Vel Bright", 0.3f);

        // --- Nonlinear
        addPercent (ids::drop, "Pitch Drop", 0.1f);
        addPercent (ids::tension, "Tension", 0.0f);
        addPercent (ids::rattle, "Rattle", 0.0f);
        addPercent (ids::gap, "Gap", 0.3f);

        // --- Body
        group->addChild (std::make_unique<AudioParameterChoice> (id (ids::bodyModel), prefix + "Body", bodyNames, 0));
        group->addChild (std::make_unique<AudioParameterFloat> (
            id (ids::bodyTune), prefix + "Body Tune", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (semitoneText)));
        addSeconds (ids::bodyDecay, "Body Decay", 0.05f, 10.0f, 1.0f, 0.6f);
        addPercent (ids::bodyBlend, "Body Blend", 0.0f);
        addPercent (ids::bodyCouple, "Body Couple", 0.5f);

        // --- Strip: width, trigger note, mixer
        addPercent (ids::width, "Width", 0.3f);
        group->addChild (std::make_unique<AudioParameterInt> (
            id (ids::note), prefix + "Note", 0, 127, 36 + e, AudioParameterIntAttributes().withStringFromValueFunction (noteText)));
        group->addChild (std::make_unique<AudioParameterFloat> (
            id (ids::level), prefix + "Level", NormalisableRange<float> (-48.0f, 6.0f, 0.0f, 2.5f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
        group->addChild (std::make_unique<AudioParameterFloat> (
            id (ids::pan), prefix + "Pan", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (panText).withValueFromStringFunction (panValue)));
        group->addChild (std::make_unique<AudioParameterBool> (id (ids::mute), prefix + "Mute", false));
        group->addChild (std::make_unique<AudioParameterBool> (id (ids::solo), prefix + "Solo", false));
        group->addChild (std::make_unique<AudioParameterBool> (id (ids::ownOut), prefix + "Own Output", false));

        layout.add (std::move (group));
    }

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ids::gain, 1 }, "Output", NormalisableRange<float> (-36.0f, 6.0f), -6.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));

    return layout;
}

// Main stereo mix, plus an optional stereo output per engine (off until the host enables it).
juce::AudioProcessor::BusesProperties MaterialPercussionProcessor::makeBuses()
{
    auto buses = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
    for (int e = 0; e < ids::kNumEngines; ++e)
        buses = buses.withOutput ("Engine " + juce::String (e + 1), juce::AudioChannelSet::stereo(), false);
    return buses;
}

MaterialPercussionProcessor::MaterialPercussionProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "MaterialPercussion", createParameterLayout())
{
    mp::initModeTables();

    for (int e = 0; e < kNumEngines; ++e)
        for (size_t i = 0; i < ids::engineParams.size(); ++i)
        {
            auto* p = apvts.getRawParameterValue (ids::engineId (e, ids::engineParams[i]));
            jassert (p != nullptr);
            engines[(size_t) e].params.values[i] = p;
        }
    masterGainParam = apvts.getRawParameterValue (ids::gain);

    for (auto& l : modeLevels)
        l.store (0.0f);
    for (auto& l : bodyLevels)
        l.store (0.0f);
    for (auto& l : engineLevels)
        l.store (0.0f);

    // A fresh instance starts with the first factory kit (a host restoring a session
    // replaces it straight away).
    applyKit (kits::makeFactoryKit (0));

    for (int e = 0; e < kNumEngines; ++e)
        updateEngine (e);
}

MaterialPercussionProcessor::~MaterialPercussionProcessor()
{
    cancelLoad = true;
    loader.removeAllJobs (true, 10000);
    cancelPendingUpdate();
}

float MaterialPercussionProcessor::EngineParams::get (const char* base) const noexcept
{
    const int i = baseIndex (base);
    return i >= 0 && values[(size_t) i] != nullptr ? values[(size_t) i]->load() : 0.0f;
}

float MaterialPercussionProcessor::engineParam (int engine, const char* base) const noexcept
{
    return engines[(size_t) juce::jlimit (0, kNumEngines - 1, engine)].params.get (base);
}

int MaterialPercussionProcessor::getEngineNote (int engine) const noexcept
{
    return juce::roundToInt (engineParam (engine, ids::note));
}

juce::String MaterialPercussionProcessor::getEngineName (int engine) const
{
    return apvts.state.getProperty (ids::engineNameProperty (engine), "Engine " + juce::String (engine + 1)).toString();
}

void MaterialPercussionProcessor::setEngineName (int engine, const juce::String& name)
{
    apvts.state.setProperty (ids::engineNameProperty (engine), name.substring (0, 24), nullptr);
}

//==============================================================================
mp::ModeParams MaterialPercussionProcessor::getModeParams (int engine, const mp::CaptureData* capture) const noexcept
{
    mp::ModeParams p;
    p.model = (mp::Model) juce::jlimit (0, mp::kNumModels - 1, juce::roundToInt (engineParam (engine, ids::model)));
    p.shape = engineParam (engine, ids::shape);
    p.position = engineParam (engine, ids::position);
    p.decay = engineParam (engine, ids::decay);
    p.damping = engineParam (engine, ids::damping);
    attachCapture (p, capture);
    return p;
}

bool MaterialPercussionProcessor::getBodyParams (int engine, mp::ModeParams& out, const mp::CaptureData* capture) const noexcept
{
    const int choice = juce::jlimit (0, mp::kNumModels, juce::roundToInt (engineParam (engine, ids::bodyModel)));
    out = getModeParams (engine, nullptr);
    out.model = (mp::Model) juce::jmax (0, choice - 1);
    out.decay = engineParam (engine, ids::bodyDecay);
    out.shape = 0.5f;
    attachCapture (out, capture);
    return choice > 0;
}

mp::VoiceSettings MaterialPercussionProcessor::readVoiceSettings (int engine) const noexcept
{
    const auto get = [this, engine] (const char* base) { return engineParam (engine, base); };

    mp::VoiceSettings s;
    s.pitchHz = get (ids::pitch);
    s.keyTrack = false; // each engine plays its own note at its own pitch

    s.exciter = (mp::ExciterType) juce::jlimit (0, mp::kNumExciters - 1, juce::roundToInt (get (ids::exciter)));
    s.hardness = get (ids::hardness);
    s.color = get (ids::color);
    s.length = get (ids::length);
    s.bounce = get (ids::bounce);
    s.noise = get (ids::noise);
    s.velBright = get (ids::velBright);

    s.drop = get (ids::drop);
    s.tension = get (ids::tension);
    s.rattle = get (ids::rattle);
    s.gap = get (ids::gap);

    mp::ModeParams bodyParams;
    s.bodyOn = getBodyParams (engine, bodyParams, nullptr);
    s.bodyTune = get (ids::bodyTune);
    s.bodyBlend = get (ids::bodyBlend);
    s.bodyCouple = get (ids::bodyCouple);
    s.bodyGain = mp::getModelInfo (bodyParams.model).gain;

    s.width = get (ids::width);
    s.gain = mp::getModelInfo (getModeParams (engine, nullptr).model).gain;
    return s;
}

//==============================================================================
void MaterialPercussionProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& en = engines[(size_t) e];
        for (auto& v : en.voices)
            v.prepare (sampleRate);
        en.scratch.setSize (2, juce::jmax (1, samplesPerBlock));
        en.gainL.reset (sampleRate, 0.02);
        en.gainR.reset (sampleRate, 0.02);
        const auto [l, r] = mixerGains (e);
        en.gainL.setCurrentAndTargetValue (l); // start at the right level, not a fade from the last one
        en.gainR.setCurrentAndTargetValue (r);
        en.lastModeParams = {};
        en.lastBodyParams = {};
        updateEngine (e);
    }

    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (masterGainParam->load()));
    keyboardState.reset();
}

// Left/right gain of an engine's mixer strip: level, constant-power pan, mute and solo,
// plus a fixed 6 dB of headroom so six engines can play at once without clipping.
std::pair<float, float> MaterialPercussionProcessor::mixerGains (int engine) const noexcept
{
    constexpr float headroom = 0.5f;
    bool anySolo = false;
    for (const auto& en : engines)
        anySolo = anySolo || en.params.get (ids::solo) > 0.5f;

    const auto& p = engines[(size_t) engine].params;
    const bool audible = p.get (ids::mute) < 0.5f && (! anySolo || p.get (ids::solo) > 0.5f);
    const float levelDb = p.get (ids::level);
    const float gain = audible && levelDb > -47.9f ? headroom * juce::Decibels::decibelsToGain (levelDb) : 0.0f;
    const float angle = (p.get (ids::pan) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    return { gain * std::cos (angle) * juce::MathConstants<float>::sqrt2, gain * std::sin (angle) * juce::MathConstants<float>::sqrt2 };
}

bool MaterialPercussionProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& set = layouts.outputBuses.getReference (i);
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo())
            return false;
    }
    return layouts.inputBuses.isEmpty();
}

// Recomputes an engine's mode sets when its knobs (or capture) changed, and fills in the
// per-block render context.
void MaterialPercussionProcessor::updateEngine (int engine) noexcept
{
    auto& en = engines[(size_t) engine];
    const auto* capture = en.audioCapture.get();

    const auto params = getModeParams (engine, capture);
    if (! (params == en.lastModeParams))
    {
        mp::computeModes (params, en.modeSet);
        en.lastModeParams = params;
        ++en.modeSetVersion;
    }

    mp::ModeParams bodyParams;
    const bool bodyOn = getBodyParams (engine, bodyParams, capture);
    if (bodyOn != en.lastBodyOn || ! (bodyParams == en.lastBodyParams))
    {
        mp::computeModes (bodyParams, en.bodyModeSet);
        en.lastBodyParams = bodyParams;
        en.lastBodyOn = bodyOn;
        ++en.bodyModeSetVersion;
    }

    auto& ctx = en.context;
    ctx.modes = &en.modeSet;
    ctx.modesVersion = en.modeSetVersion;
    ctx.bodyModes = &en.bodyModeSet;
    ctx.bodyVersion = en.bodyModeSetVersion;
    ctx.params = params;
    ctx.settings = readVoiceSettings (engine);
    ctx.sample = {};
    if (capture != nullptr && ! capture->residual.empty())
        ctx.sample = { capture->residual.data(), (int) capture->residual.size(), capture->residualRate, capture->residualForceNorm };
}

void MaterialPercussionProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    auto mainBus = getBusBuffer (buffer, false, 0);
    if (mainBus.getNumChannels() < 2 || numSamples == 0)
        return;

    // Merge in hits triggered from the UI (clicking the object or an engine pad).
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    // Pick up newly loaded captures. Swapping shared_ptrs neither allocates nor frees; the
    // old ones go back to the message thread through pendingCapture.
    if (captureSwapLock.tryEnter())
    {
        for (auto& en : engines)
            if (en.pendingCaptureChanged)
            {
                std::swap (en.audioCapture, en.pendingCapture);
                en.pendingCaptureChanged = false;
            }
        captureSwapLock.exit();
    }

    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& en = engines[(size_t) e];
        updateEngine (e);
        if (en.scratch.getNumSamples() < numSamples)
            en.scratch.setSize (2, numSamples, false, false, true); // only if the host exceeds its block size
        en.scratch.clear (0, numSamples);
        for (auto& v : en.voices)
            v.clearPeaks();
    }

    // Render between MIDI events for sample-accurate hits.
    int position = 0;
    for (const auto meta : midi)
    {
        const int eventPos = juce::jlimit (0, numSamples, meta.samplePosition);
        if (eventPos > position)
        {
            renderEngines (position, eventPos - position);
            position = eventPos;
        }
        handleMidi (meta.getMessage());
    }
    if (position < numSamples)
        renderEngines (position, numSamples - position);

    // Mixer: level, pan, mute/solo, then the main mix or the engine's own output.
    std::array<bool, kNumEngines + 1> busUsed {};
    busUsed[0] = true;

    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& en = engines[(size_t) e];
        const auto [targetL, targetR] = mixerGains (e);
        en.gainL.setTargetValue (targetL);
        en.gainR.setTargetValue (targetR);

        int busIndex = 0;
        if (en.params.get (ids::ownOut) > 0.5f && e + 1 < getBusCount (false))
            if (auto* bus = getBus (false, e + 1); bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() >= 2)
                busIndex = e + 1;
        auto dest = busIndex == 0 ? mainBus : getBusBuffer (buffer, false, busIndex);
        busUsed[(size_t) busIndex] = true;

        const float* inL = en.scratch.getReadPointer (0);
        const float* inR = en.scratch.getReadPointer (1);
        float* outL = dest.getWritePointer (0);
        float* outR = dest.getWritePointer (1);
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float l = inL[i] * en.gainL.getNextValue();
            const float r = inR[i] * en.gainR.getNextValue();
            outL[i] += l;
            outR[i] += r;
            peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
        }
        if (peak > engineLevels[(size_t) e].load (std::memory_order_relaxed))
            engineLevels[(size_t) e].store (peak, std::memory_order_relaxed);
    }

    // Master output gain + safety soft clip on every output in use.
    const float g0 = outputGain.getCurrentValue();
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (masterGainParam->load()));
    outputGain.skip (numSamples);
    const float g1 = outputGain.getCurrentValue();
    for (int b = 0; b <= kNumEngines; ++b)
    {
        if (! busUsed[(size_t) b])
            continue;
        auto bus = b == 0 ? mainBus : getBusBuffer (buffer, false, b);
        for (int ch = 0; ch < bus.getNumChannels(); ++ch)
        {
            bus.applyGainRamp (ch, 0, numSamples, g0, g1);
            auto* d = bus.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                d[i] = softClip (d[i]);
        }
    }

    publishLevels();
}

void MaterialPercussionProcessor::renderEngines (int start, int numSamples) noexcept
{
    for (auto& en : engines)
    {
        auto* left = en.scratch.getWritePointer (0, start);
        auto* right = en.scratch.getWritePointer (1, start);
        for (auto& v : en.voices)
            v.render (left, right, numSamples, en.context);
    }
}

void MaterialPercussionProcessor::handleMidi (const juce::MidiMessage& message) noexcept
{
    if (message.isNoteOn())
    {
        noteOn (message.getNoteNumber(), message.getFloatVelocity());
    }
    else if (message.isNoteOff())
    {
        for (int e = 0; e < kNumEngines; ++e)
            if (getEngineNote (e) == message.getNoteNumber())
                for (auto& v : engines[(size_t) e].voices)
                    v.release (message.getNoteNumber()); // only ends bows/scrapes; struck objects ring on
    }
    else if (message.isAllSoundOff())
    {
        for (auto& en : engines)
            for (auto& v : en.voices)
                v.reset();
    }
}

void MaterialPercussionProcessor::noteOn (int note, float velocity) noexcept
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        if (getEngineNote (e) != note)
            continue;

        auto& en = engines[(size_t) e];
        mp::Voice* target = nullptr;

        // Hitting an object that is still ringing adds to it, like hitting a real drum twice...
        for (auto& v : en.voices)
            if (v.isActive()) { target = &v; break; }

        // ...otherwise use a free voice.
        if (target == nullptr)
            target = &en.voices.front();

        target->strike (note, velocity, en.context);
    }
}

void MaterialPercussionProcessor::publishLevels() noexcept
{
    auto publish = [] (auto& slots, int index, float peak)
    {
        auto& slot = slots[(size_t) index];
        if (peak > slot.load (std::memory_order_relaxed))
            slot.store (peak, std::memory_order_relaxed);
    };

    const auto& en = engines[(size_t) juce::jlimit (0, kNumEngines - 1, displayEngine.load (std::memory_order_relaxed))];
    for (int m = 0; m < mp::kMaxModes; ++m)
    {
        float peak = 0.0f;
        for (const auto& v : en.voices)
            peak = std::max (peak, v.getModePeak (m));
        publish (modeLevels, m, peak);
    }
    for (int m = 0; m < mp::Voice::kBodyModes; ++m)
    {
        float peak = 0.0f;
        for (const auto& v : en.voices)
            peak = std::max (peak, v.getBodyPeak (m));
        publish (bodyLevels, m, peak);
    }
}

//==============================================================================
juce::AudioProcessorEditor* MaterialPercussionProcessor::createEditor()
{
    return new MaterialPercussionEditor (*this);
}

void MaterialPercussionProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    for (int e = 0; e < kNumEngines; ++e)
        if (auto capture = getCapture (e))
        {
            auto tree = captureToTree (*capture);
            tree.setProperty ("engine", e, nullptr);
            state.appendChild (tree, nullptr);
        }
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MaterialPercussionProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    upgradeOldState (tree);

    std::array<juce::ValueTree, kNumEngines> captures;
    for (int i = tree.getNumChildren(); --i >= 0;)
    {
        auto child = tree.getChild (i);
        if (child.hasType (kCaptureTag))
        {
            const int e = juce::jlimit (0, kNumEngines - 1, (int) child.getProperty ("engine", 0));
            captures[(size_t) e] = child;
            tree.removeChild (child, nullptr);
        }
    }
    apvts.replaceState (tree);

    // A state without a capture for an engine clears it: it belonged to the old patch.
    for (int e = 0; e < kNumEngines; ++e)
        installCapture (e, captures[(size_t) e].isValid() ? captureFromTree (captures[(size_t) e]) : nullptr, false);
}

// Sessions saved before there were six engines: their single sound becomes engine 1.
void MaterialPercussionProcessor::upgradeOldState (juce::ValueTree& state)
{
    bool old = false;
    for (const auto& child : state)
        if (child.hasType ("PARAM") && child.getProperty ("id").toString() == ids::model)
            old = true;
    if (! old)
        return;

    for (int i = state.getNumChildren(); --i >= 0;)
    {
        auto child = state.getChild (i);
        if (! child.hasType ("PARAM"))
            continue;
        const auto id = child.getProperty ("id").toString();
        if (id == "keytrack")
            state.removeChild (i, nullptr);
        else if (id != ids::gain)
            child.setProperty ("id", ids::engineId (0, id.toRawUTF8()), nullptr);
    }
}

//==============================================================================
// Kits

juce::ValueTree MaterialPercussionProcessor::createKit (const juce::String& name) const
{
    juce::ValueTree kit (kits::kitTag);
    kit.setProperty ("name", name, nullptr);
    kit.setProperty ("version", 1, nullptr);
    for (int e = 0; e < kNumEngines; ++e)
    {
        juce::ValueTree engine (kits::engineTag);
        engine.setProperty ("index", e, nullptr);
        engine.setProperty ("name", getEngineName (e), nullptr);
        for (const char* base : ids::engineParams)
            engine.setProperty (base, engineParam (e, base), nullptr);
        if (auto capture = getCapture (e))
            engine.appendChild (captureToTree (*capture), nullptr);
        kit.appendChild (engine, nullptr);
    }
    return kit;
}

void MaterialPercussionProcessor::applyKit (const juce::ValueTree& kit)
{
    if (! kit.hasType (kits::kitTag))
        return;

    for (int e = 0; e < kNumEngines; ++e)
    {
        juce::ValueTree engine;
        for (const auto& child : kit)
            if (child.hasType (kits::engineTag) && (int) child.getProperty ("index", -1) == e)
                engine = child;

        for (const char* base : ids::engineParams)
        {
            const auto id = ids::engineId (e, base);
            if (auto* p = apvts.getParameter (id))
            {
                const float value = engine.hasProperty (base) ? (float) engine.getProperty (base)
                                                              : p->convertFrom0to1 (p->getDefaultValue());
                setParameter (id, value);
            }
        }
        setEngineName (e, engine.getProperty ("name", "Engine " + juce::String (e + 1)).toString());

        const auto capture = engine.getChildWithName (kCaptureTag);
        installCapture (e, capture.isValid() ? captureFromTree (capture) : nullptr, false);
    }
    apvts.state.setProperty (ids::kitNameProperty, kit.getProperty ("name").toString(), nullptr);
}

juce::String MaterialPercussionProcessor::getKitName() const
{
    return apvts.state.getProperty (ids::kitNameProperty).toString();
}

//==============================================================================
// Capture

namespace
{
juce::String floatsToText (const float* data, size_t count)
{
    return juce::MemoryBlock (data, count * sizeof (float)).toBase64Encoding();
}

std::vector<float> textToFloats (const juce::String& text)
{
    juce::MemoryBlock block;
    if (! block.fromBase64Encoding (text))
        return {};
    std::vector<float> out (block.getSize() / sizeof (float));
    std::memcpy (out.data(), block.getData(), out.size() * sizeof (float));
    return out;
}

// Reads up to 30 s of the file, mixed to mono, and analyses it.
juce::String readAndAnalyse (const juce::File& file, mp::CaptureData& out, const std::atomic<bool>& cancel)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return "Can't read " + file.getFileName() + " as audio";
    if (reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        return file.getFileName() + " has no audio in it";

    const int numSamples = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (30.0 * reader->sampleRate));
    const int numChannels = (int) juce::jlimit (1u, 8u, reader->numChannels);
    juce::AudioBuffer<float> buffer (numChannels, numSamples);
    if (! reader->read (buffer.getArrayOfWritePointers(), numChannels, 0, numSamples))
        return "Can't read " + file.getFileName();

    std::vector<float> mono ((size_t) numSamples, 0.0f);
    for (int ch = 0; ch < numChannels; ++ch)
        juce::FloatVectorOperations::addWithMultiply (mono.data(), buffer.getReadPointer (ch), 1.0f / (float) numChannels, numSamples);

    const auto error = mp::analyseRecording (mono.data(), numSamples, reader->sampleRate, out, &cancel);
    out.name = file.getFileNameWithoutExtension().toStdString();
    return juce::String (error);
}
} // namespace

juce::String MaterialPercussionProcessor::getCaptureWildcard()
{
    return "*.wav;*.aif;*.aiff;*.flac;*.ogg";
}

void MaterialPercussionProcessor::loadCaptureFile (int engine, const juce::File& file)
{
    engine = juce::jlimit (0, kNumEngines - 1, engine);
    const int generation = ++loadGeneration[(size_t) engine];
    {
        const juce::ScopedLock sl (loadLock);
        auto& en = engines[(size_t) engine];
        en.loadBusy = true;
        en.loadMessage = "Analysing " + file.getFileName() + "...";
    }

    loader.addJob ([this, engine, generation, file]
    {
        auto data = std::make_shared<mp::CaptureData>();
        const auto error = readAndAnalyse (file, *data, cancelLoad);
        if (cancelLoad || loadGeneration[(size_t) engine] != generation)
            return; // shutting down, or a newer file was dropped on this engine
        {
            const juce::ScopedLock sl (loadLock);
            auto& en = engines[(size_t) engine];
            en.loadBusy = false;
            en.loadMessage = error;
            if (error.isEmpty())
                en.loadedCapture = std::move (data);
        }
        triggerAsyncUpdate();
    });
}

void MaterialPercussionProcessor::handleAsyncUpdate()
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        std::shared_ptr<mp::CaptureData> data;
        {
            const juce::ScopedLock sl (loadLock);
            data = std::move (engines[(size_t) e].loadedCapture);
            engines[(size_t) e].loadedCapture.reset();
        }
        if (data != nullptr)
            installCapture (e, std::move (data), true);
    }
}

std::shared_ptr<const mp::CaptureData> MaterialPercussionProcessor::getCapture (int engine) const
{
    const juce::ScopedLock sl (uiCaptureLock);
    return engines[(size_t) juce::jlimit (0, kNumEngines - 1, engine)].uiCapture;
}

bool MaterialPercussionProcessor::isCaptureBusy (int engine) const
{
    const juce::ScopedLock sl (loadLock);
    return engines[(size_t) juce::jlimit (0, kNumEngines - 1, engine)].loadBusy;
}

juce::String MaterialPercussionProcessor::getCaptureMessage (int engine) const
{
    const juce::ScopedLock sl (loadLock);
    return engines[(size_t) juce::jlimit (0, kNumEngines - 1, engine)].loadMessage;
}

void MaterialPercussionProcessor::installCapture (int engine, std::shared_ptr<mp::CaptureData> data, bool setKnobs)
{
    auto& en = engines[(size_t) engine];
    if (data != nullptr)
        data->id = nextCaptureId++;
    std::shared_ptr<const mp::CaptureData> capture = std::move (data);

    {
        const juce::ScopedLock sl (uiCaptureLock);
        en.uiCapture = capture;
    }

    // Hand it to the audio thread. Whatever was pending before is released here, outside
    // the spin lock, on this thread.
    std::shared_ptr<const mp::CaptureData> old = capture;
    {
        const juce::SpinLock::ScopedLockType sl (captureSwapLock);
        std::swap (en.pendingCapture, old);
        en.pendingCaptureChanged = true;
    }
    old.reset();

    if (setKnobs && capture != nullptr)
    {
        // Switch to the capture with every knob at its neutral setting, so the first hit
        // sounds like the recording.
        auto set = [this, engine] (const char* base, float value) { setParameter (ids::engineId (engine, base), value); };
        set (ids::model, (float) mp::Model::Captured);
        set (ids::pitch, capture->modes.refHz);
        set (ids::shape, 0.5f);
        set (ids::position, 0.5f);
        set (ids::decay, 1.0f);
        set (ids::damping, 0.5f);
        set (ids::exciter, (float) mp::ExciterType::Sample);
        set (ids::hardness, 1.0f);
        set (ids::color, 0.5f);
        set (ids::bounce, 0.0f);
        set (ids::noise, 1.0f);
        if (! capture->name.empty())
            setEngineName (engine, juce::String (capture->name));
    }
}

void MaterialPercussionProcessor::setParameter (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

juce::ValueTree MaterialPercussionProcessor::captureToTree (const mp::CaptureData& data)
{
    std::vector<float> modes;
    for (const auto& m : data.modes.modes)
        modes.insert (modes.end(), { m.hz, m.amp, m.t60 });

    juce::ValueTree tree (kCaptureTag);
    tree.setProperty ("name", juce::String (data.name), nullptr);
    tree.setProperty ("refHz", data.modes.refHz, nullptr);
    tree.setProperty ("rate", data.residualRate, nullptr);
    tree.setProperty ("forceNorm", data.residualForceNorm, nullptr);
    tree.setProperty ("seconds", data.seconds, nullptr);
    tree.setProperty ("modes", floatsToText (modes.data(), modes.size()), nullptr);
    tree.setProperty ("residual", floatsToText (data.residual.data(), data.residual.size()), nullptr);
    tree.setProperty ("overview", floatsToText (data.overview.data(), data.overview.size()), nullptr);
    return tree;
}

std::shared_ptr<mp::CaptureData> MaterialPercussionProcessor::captureFromTree (const juce::ValueTree& tree)
{
    auto data = std::make_shared<mp::CaptureData>();
    data->name = tree.getProperty ("name").toString().toStdString();
    data->modes.refHz = juce::jlimit (1.0f, 20000.0f, (float) tree.getProperty ("refHz", 100.0f));
    data->residualRate = juce::jlimit (1000.0, 768000.0, (double) tree.getProperty ("rate", 48000.0));
    data->residualForceNorm = (float) tree.getProperty ("forceNorm", 1.0f);
    data->seconds = (float) tree.getProperty ("seconds", 0.0f);

    const auto modes = textToFloats (tree.getProperty ("modes").toString());
    for (size_t i = 0; i + 2 < modes.size() && data->modes.modes.size() < (size_t) mp::kMaxModes; i += 3)
        if (std::isfinite (modes[i]) && std::isfinite (modes[i + 1]) && std::isfinite (modes[i + 2]) && modes[i] > 0.0f)
            data->modes.modes.push_back ({ modes[i], modes[i + 1], juce::jlimit (0.005f, 60.0f, modes[i + 2]) });

    data->residual = textToFloats (tree.getProperty ("residual").toString());
    for (auto& v : data->residual)
        if (! std::isfinite (v))
            v = 0.0f;
    data->overview = textToFloats (tree.getProperty ("overview").toString());

    if (data->modes.modes.empty())
        return nullptr;
    return data;
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MaterialPercussionProcessor();
}
