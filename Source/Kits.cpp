#include "Kits.h"

#include "Params.h"

#include <initializer_list>


namespace kits
{
namespace
{
struct Setting
{
    const char* id;
    float value;
};

// Model and exciter indices, as the parameters number them
enum M { Membrane, Wood, Metal, Glass, Bell, String, Tube, Wire, Captured };
enum X { Mallet, Bow, Scrape, Particles, Feedback, Sample };

juce::ValueTree engine (int index, const char* name, std::initializer_list<Setting> settings)
{
    juce::ValueTree e (engineTag);
    e.setProperty ("index", index, nullptr);
    e.setProperty ("name", name, nullptr);
    e.setProperty (ids::note, 36 + index, nullptr);
    for (const auto& [id, value] : settings)
        e.setProperty (id, value, nullptr);
    return e;
}

juce::ValueTree kit (const char* name, std::initializer_list<juce::ValueTree> engines)
{
    juce::ValueTree k (kitTag);
    k.setProperty ("name", name, nullptr);
    k.setProperty ("version", 1, nullptr);
    for (const auto& e : engines)
        k.appendChild (e, nullptr);
    return k;
}

juce::ValueTree studioKit()
{
    return kit ("Studio Kit", {
        engine (0, "Kick", { { ids::model, Membrane }, { ids::pitch, 48 }, { ids::decay, 0.6f }, { ids::damping, 0.75f },
                             { ids::shape, 0.15f }, { ids::position, 0.05f }, { ids::hardness, 0.3f }, { ids::drop, 0.5f },
                             { ids::level, 2.0f } }),
        engine (1, "Snare", { { ids::model, Membrane }, { ids::pitch, 190 }, { ids::decay, 0.4f }, { ids::damping, 0.55f },
                              { ids::shape, 0.05f }, { ids::position, 0.5f }, { ids::hardness, 0.75f }, { ids::noise, 0.5f },
                              { ids::rattle, 0.65f }, { ids::gap, 0.1f } }),
        engine (2, "Closed Hat", { { ids::model, Metal }, { ids::pitch, 560 }, { ids::decay, 0.07f }, { ids::damping, 0.15f },
                                   { ids::shape, 0.55f }, { ids::position, 0.9f }, { ids::hardness, 1.0f }, { ids::noise, 0.35f },
                                   { ids::rattle, 0.3f }, { ids::gap, 0.04f }, { ids::drop, 0.0f }, { ids::width, 0.7f },
                                   { ids::pan, 0.25f }, { ids::level, -4.0f } }),
        engine (3, "Open Hat", { { ids::model, Metal }, { ids::pitch, 560 }, { ids::decay, 0.5f }, { ids::damping, 0.2f },
                                 { ids::shape, 0.55f }, { ids::position, 0.9f }, { ids::hardness, 1.0f }, { ids::noise, 0.25f },
                                 { ids::rattle, 0.35f }, { ids::gap, 0.04f }, { ids::tension, 0.15f }, { ids::drop, 0.0f },
                                 { ids::width, 0.7f }, { ids::pan, 0.25f }, { ids::level, -5.0f } }),
        engine (4, "Tom", { { ids::model, Membrane }, { ids::pitch, 105 }, { ids::decay, 0.8f }, { ids::damping, 0.6f },
                            { ids::shape, 0.65f }, { ids::position, 0.35f }, { ids::hardness, 0.55f }, { ids::drop, 0.3f },
                            { ids::pan, -0.3f }, { ids::level, -1.0f } }),
        engine (5, "Clap", { { ids::model, Membrane }, { ids::pitch, 1100 }, { ids::decay, 0.12f }, { ids::damping, 0.3f },
                             { ids::position, 0.9f }, { ids::hardness, 0.95f }, { ids::noise, 1.0f }, { ids::bounce, 0.22f },
                             { ids::drop, 0.0f }, { ids::velBright, 0.4f }, { ids::level, 0.0f } }),
    });
}

juce::ValueTree junkyardKit()
{
    return kit ("Junkyard", {
        engine (0, "Pipe Kick", { { ids::model, Tube }, { ids::pitch, 42 }, { ids::decay, 0.35f }, { ids::damping, 0.8f },
                                  { ids::shape, 0.0f }, { ids::position, 0.1f }, { ids::hardness, 0.25f }, { ids::drop, 0.55f },
                                  { ids::tension, 0.25f }, { ids::level, 2.0f } }),
        engine (1, "Tin Snare", { { ids::model, Metal }, { ids::pitch, 260 }, { ids::decay, 0.25f }, { ids::damping, 0.4f },
                                  { ids::shape, 0.3f }, { ids::position, 0.6f }, { ids::hardness, 0.85f }, { ids::noise, 0.35f },
                                  { ids::rattle, 0.8f }, { ids::gap, 0.06f } }),
        engine (2, "Glass Tick", { { ids::model, Glass }, { ids::pitch, 1700 }, { ids::decay, 0.06f }, { ids::damping, 0.1f },
                                   { ids::shape, 0.8f }, { ids::position, 0.8f }, { ids::hardness, 1.0f }, { ids::rattle, 0.5f },
                                   { ids::gap, 0.03f }, { ids::drop, 0.0f }, { ids::pan, 0.3f }, { ids::level, -3.0f } }),
        engine (3, "Scrape", { { ids::model, Metal }, { ids::pitch, 330 }, { ids::decay, 0.3f }, { ids::exciter, Scrape },
                               { ids::length, 0.18f }, { ids::hardness, 0.55f }, { ids::color, 0.7f }, { ids::drop, 0.0f },
                               { ids::pan, -0.2f }, { ids::level, 0.0f } }),
        engine (4, "Clank", { { ids::model, Bell }, { ids::pitch, 310 }, { ids::decay, 0.5f }, { ids::damping, 0.6f },
                              { ids::position, 0.7f }, { ids::hardness, 0.95f }, { ids::tension, 0.45f }, { ids::rattle, 0.2f },
                              { ids::gap, 0.2f }, { ids::level, -3.0f } }),
        engine (5, "Spring", { { ids::model, Wire }, { ids::pitch, 75 }, { ids::decay, 0.8f }, { ids::damping, 0.6f },
                               { ids::shape, 0.9f }, { ids::hardness, 0.6f }, { ids::rattle, 0.45f }, { ids::gap, 0.15f },
                               { ids::drop, 0.3f }, { ids::pan, -0.35f }, { ids::level, -2.0f } }),
    });
}

juce::ValueTree malletKit()
{
    return kit ("Mallets & Glass", {
        engine (0, "Low Bar", { { ids::model, Wood }, { ids::pitch, 110 }, { ids::decay, 1.5f }, { ids::shape, 1.0f },
                                { ids::position, 0.2f }, { ids::hardness, 0.45f }, { ids::drop, 0.0f } }),
        engine (1, "Marimba", { { ids::model, Wood }, { ids::pitch, 330 }, { ids::decay, 1.2f }, { ids::shape, 1.0f },
                                { ids::position, 0.3f }, { ids::hardness, 0.55f }, { ids::drop, 0.0f }, { ids::pan, 0.2f } }),
        engine (2, "Glass", { { ids::model, Glass }, { ids::pitch, 880 }, { ids::decay, 0.8f }, { ids::shape, 0.3f },
                              { ids::position, 0.6f }, { ids::hardness, 0.8f }, { ids::drop, 0.0f }, { ids::pan, -0.25f },
                              { ids::level, -3.0f } }),
        engine (3, "Bell", { { ids::model, Bell }, { ids::pitch, 440 }, { ids::decay, 0.8f }, { ids::shape, 0.5f },
                             { ids::hardness, 0.9f }, { ids::drop, 0.0f }, { ids::level, -4.0f } }),
        engine (4, "Gong", { { ids::model, Metal }, { ids::pitch, 70 }, { ids::decay, 3.0f }, { ids::shape, 0.1f },
                             { ids::position, 0.3f }, { ids::hardness, 0.35f }, { ids::tension, 0.6f }, { ids::drop, 0.0f },
                             { ids::level, -2.0f } }),
        engine (5, "Shaker", { { ids::model, Wood }, { ids::pitch, 1800 }, { ids::decay, 0.15f }, { ids::exciter, Particles },
                               { ids::length, 0.15f }, { ids::hardness, 0.6f }, { ids::color, 0.7f }, { ids::drop, 0.0f },
                               { ids::pan, 0.35f }, { ids::level, -1.0f } }),
    });
}

juce::ValueTree initKit()
{
    return kit ("Init", {
        engine (0, "Engine 1", {}), engine (1, "Engine 2", {}), engine (2, "Engine 3", {}),
        engine (3, "Engine 4", {}), engine (4, "Engine 5", {}), engine (5, "Engine 6", {}),
    });
}
} // namespace

juce::StringArray getFactoryKitNames()
{
    return { "Studio Kit", "Junkyard", "Mallets & Glass", "Init" };
}

juce::ValueTree makeFactoryKit (int index)
{
    switch (index)
    {
        case 0:  return studioKit();
        case 1:  return junkyardKit();
        case 2:  return malletKit();
        default: return initKit();
    }
}

juce::File getUserKitFolder()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                      .getChildFile ("Material Percussion").getChildFile ("Kits");
    folder.createDirectory();
    return folder;
}

juce::Array<juce::File> findUserKits()
{
    auto files = getUserKitFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    return files;
}

bool saveKitFile (const juce::ValueTree& kit, const juce::File& file)
{
    if (auto xml = kit.createXml())
        return xml->writeTo (file);
    return false;
}

juce::ValueTree loadKitFile (const juce::File& file)
{
    if (auto xml = juce::XmlDocument::parse (file))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.hasType (kitTag))
            return tree;
    }
    return {};
}
} // namespace kits
