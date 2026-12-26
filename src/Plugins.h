#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Trie sur le chemin : charger tous les VST3 du PC pour lire leur éditeur serait lent et risqué.
inline bool estCandidat (const juce::String& chemin)
{
    const auto f = juce::File::createFileWithoutCheckingPath (chemin);
    return f.getFileName().containsIgnoreCase ("Archetype")
        || f.getParentDirectory().getFileName().equalsIgnoreCase ("Neural DSP");
}

inline bool estNeuralDsp (const juce::PluginDescription& d)
{
    return d.manufacturerName.containsIgnoreCase ("Neural DSP");
}

// « Archetype: Tim Henson X » -> « Tim Henson »
inline juce::String nomCourt (const juce::String& nom)
{
    auto court = nom.replace ("Archetype", "", true).trimCharactersAtStart (" :-_").trim();
    if (court.endsWith (" X"))
        court = court.dropLastCharacters (2);
    return court.isEmpty() ? nom : court;
}

inline juce::File fichierEtat (const juce::File& dossier, const juce::PluginDescription& d)
{
    return dossier.getChildFile (juce::File::createLegalFileName (d.name) + "-" + juce::String::toHexString (d.uniqueId) + ".etat");
}
