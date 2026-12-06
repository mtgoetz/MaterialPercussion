#pragma once

#include <juce_data_structures/juce_data_structures.h>

// A kit is all six engines in one ValueTree:
//   <Kit name="..." version="1">
//     <Engine index="0" name="Kick" model="0" pitch="48" ... >   (parameter values by base id)
//       <Capture .../>                                             (optional, a captured sound)
//     </Engine>
//     ...
//   </Kit>
// Parameters a kit leaves out go back to their defaults when it loads.
namespace kits
{
inline constexpr const char* kitTag = "Kit";
inline constexpr const char* engineTag = "Engine";
inline constexpr const char* fileExtension = ".mpkit";

juce::StringArray getFactoryKitNames();
juce::ValueTree makeFactoryKit (int index);

// The user's kits live in Documents/Material Percussion/Kits.
juce::File getUserKitFolder();
juce::Array<juce::File> findUserKits();
bool saveKitFile (const juce::ValueTree& kit, const juce::File& file);
juce::ValueTree loadKitFile (const juce::File& file); // invalid tree if it can't be read
} // namespace kits
