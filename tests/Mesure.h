#pragma once
#include "../src/Studio.h"
#include "../src/Presets.h"
#include <iostream>

// Les deux attentes de l'interface : tri de la liste au démarrage, parcours du dossier VST3 à chaque retour sur la fenêtre.
inline void mesurerInterface()
{
    const auto mediane = [] (const char* nom, auto&& f)
    {
        std::vector<double> t;
        for (int i = 0; i < 9; ++i)
        {
            const auto d = juce::Time::getMillisecondCounterHiRes();
            f();
            t.push_back (juce::Time::getMillisecondCounterHiRes() - d);
        }
        std::cout << nom << " : premier " << t[0] << " ms, ";
        std::sort (t.begin(), t.end());
        std::cout << "mediane " << t[4] << " ms\n";
    };
    std::vector<Preset> presets;
    juce::Random hasard (1);
    for (int i = 0; i < 3030; ++i)
    {
        const auto plugin = "Archetype Plugin " + juce::String (i % 12) + " X", dossier = i % 5 != 0 ? "Artists/Nom " + juce::String (i % 40) : juce::String ("User");
        presets.push_back ({ juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (plugin + "/" + dossier + "/Preset " + juce::String (hasard.nextInt (100000)) + ".xml"), plugin, dossier });
    }
    mediane ("tri de 3030 presets", [&] { auto l = presets; trier (l.begin(), l.end(), {}); });
    juce::VST3PluginFormat vst3;
    mediane ("dossier VST3", [&] { vst3.searchPathsForPlugins (vst3.getDefaultLocationsToSearch(), true, false); });
}

// Nanosecondes par bloc de 128 échantillons à 48 kHz : médiane et écart interquartile de 40 séries.
inline void mesurerMoteur()
{
    std::vector<float> g (128, 0.1f), d (128, 0.1f), entree (128, 0.1f);
    for (auto boucles : { 0, 1, 8 })
        for (auto metronome : { false, true })
        {
            Studio s;
            s.preparer (48000.0);
            s.metronome.choisirMesure (2);
            const auto jouer = [&] (int blocs)
            {
                for (int i = 0; i < blocs; ++i)
                {
                    std::fill (g.begin(), g.end(), 0.1f);
                    std::fill (d.begin(), d.end(), 0.1f);
                    const float* e[] { entree.data() };
                    float* o[] { g.data(), d.data() };
                    s.traiter (e, 1, o, 2, 128);
                }
            };
            for (int b = 0; b < boucles; ++b)
            {
                auto* neuve = s.nouvelle ("A", {});
                jouer (800);
                s.terminer();
                while (neuve->etat != Boucle::joue) jouer (1);
                for (int c = 0; c < 2; ++c)
                {
                    s.superposer (*neuve);
                    jouer (400);
                    s.superposer (*neuve);
                    jouer (20);
                }
            }
            s.metronome.actif = metronome;
            jouer (2000);
            std::vector<double> series;
            for (int k = 0; k < 40; ++k)
            {
                const auto t = juce::Time::getHighResolutionTicks();
                jouer (750); // deux secondes de son : quatre temps
                series.push_back (juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t) * 1e9 / 750);
            }
            std::sort (series.begin(), series.end());
            std::cout << boucles << " boucles | metronome " << (metronome ? "oui" : "non") << " | " << juce::roundToInt (series[20])
                      << " ns (" << juce::roundToInt (series[10]) << " a " << juce::roundToInt (series[30]) << ")\n";
        }
}
