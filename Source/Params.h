#pragma once

#include <juce_core/juce_core.h>

#include <array>

namespace ids
{
constexpr int kNumEngines = 6;

// Every per-engine parameter has the id "e<n>_<base>", n = 1..6 (see engineId).

// Object
inline constexpr const char* model    = "model";
inline constexpr const char* pitch    = "pitch";
inline constexpr const char* decay    = "decay";
inline constexpr const char* damping  = "damping";
inline constexpr const char* shape    = "shape";
inline constexpr const char* position = "position";

// Exciter
inline constexpr const char* exciter   = "exciter";
inline constexpr const char* hardness  = "hardness";
inline constexpr const char* color     = "color";
inline constexpr const char* length    = "length";
inline constexpr const char* bounce    = "bounce";
inline constexpr const char* noise     = "noise";
inline constexpr const char* velBright = "velbright";

// Nonlinear
inline constexpr const char* drop     = "drop";
inline constexpr const char* tension  = "tension";
inline constexpr const char* rattle   = "rattle";
inline constexpr const char* gap      = "gap";

// Body
inline constexpr const char* bodyModel  = "bodymodel";
inline constexpr const char* bodyTune   = "bodytune";
inline constexpr const char* bodyDecay  = "bodydecay";
inline constexpr const char* bodyBlend  = "bodyblend";
inline constexpr const char* bodyCouple = "bodycouple";

// Engine strip: trigger note and mixer
inline constexpr const char* width    = "width";
inline constexpr const char* note     = "note";
inline constexpr const char* level    = "level";
inline constexpr const char* pan      = "pan";
inline constexpr const char* mute     = "mute";
inline constexpr const char* solo     = "solo";
inline constexpr const char* ownOut   = "ownout";

inline constexpr std::array<const char*, 29> engineParams {
    model, pitch, decay, damping, shape, position,
    exciter, hardness, color, length, bounce, noise, velBright,
    drop, tension, rattle, gap,
    bodyModel, bodyTune, bodyDecay, bodyBlend, bodyCouple,
    width, note, level, pan, mute, solo, ownOut,
};

inline juce::String engineId (int engine, const char* base)
{
    return "e" + juce::String (engine + 1) + "_" + base;
}

// Global
inline constexpr const char* gain = "gain"; // master output

// Non-automatable state stored in the plugin state tree
inline constexpr const char* themeProperty = "theme";
inline constexpr const char* selectedEngineProperty = "selectedEngine";
inline constexpr const char* kitNameProperty = "kitName";
inline juce::String engineNameProperty (int engine) { return "engineName" + juce::String (engine + 1); }
} // namespace ids
