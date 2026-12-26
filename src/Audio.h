#pragma once
#include "Studio.h"

// Entre la carte son et le plugin : garde la guitare brute, laisse jouer le plugin, puis ajoute le studio.
class SortieAudio : public juce::AudioIODeviceCallback
{
public:
    SortieAudio (juce::AudioProcessorPlayer& l, Studio& s) : lecteur (l), studio (s), tete (s) {}

    // Tempo et mesure de Rack, pour les effets synchronisés des plugins.
    struct Tete : juce::AudioPlayHead
    {
        explicit Tete (Studio& s) : studio (s) {}
        juce::Optional<PositionInfo> getPosition() const override { return studio.position(); }
        Studio& studio;
    };

    // Préparer un plugin prend jusqu'à 40 ms sous le verrou du lecteur : le fil audio le contourne, et les boucles continuent.
    void changerPlugin (juce::AudioProcessor* plugin)
    {
        if (plugin == lecteur.getCurrentProcessor())
            return;
        enPause = true;
        studio.attendreFilAudio();
        lecteur.setProcessor (plugin);
        enPause = false;
    }

    void changerLatencePlugin (int echantillons)
    {
        latencePlugin = echantillons;
        studio.fixerLatence (latenceCarte + latencePlugin);
    }

    void audioDeviceAboutToStart (juce::AudioIODevice* d) override
    {
        guitare.setSize (2, juce::jmax (4096, d->getCurrentBufferSizeSamples() * 2));
        latenceCarte = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples();
        studio.preparer (d->getCurrentSampleRate());
        studio.fixerLatence (latenceCarte + latencePlugin);
        lecteur.audioDeviceAboutToStart (d);
        studio.demarrer();
    }

    void audioDeviceStopped() override
    {
        studio.arreter();
        lecteur.audioDeviceStopped();
    }

    void audioDeviceIOCallbackWithContext (const float* const* entree, int canauxEntree, float* const* sortie, int canauxSortie, int n,
                                           const juce::AudioIODeviceCallbackContext& contexte) override
    {
        const juce::ScopedNoDenormals sansDenormalises; // ces nombres minuscules, en fin de réverbération, coûtent cher au processeur
        // Certains pilotes partagent le même tampon pour l'entrée et la sortie.
        const auto canaux = juce::jmin (canauxEntree, 2);
        const auto tient = n <= guitare.getNumSamples();
        for (int c = 0; c < canaux && tient; ++c)
            guitare.copyFrom (c, 0, entree[c], n);
        if (enPause)
            for (int c = 0; c < canauxSortie; ++c)
                juce::FloatVectorOperations::clear (sortie[c], n);
        else
            lecteur.audioDeviceIOCallbackWithContext (entree, canauxEntree, sortie, canauxSortie, n, contexte);
        studio.traiter (guitare.getArrayOfReadPointers(), tient ? canaux : 0, sortie, canauxSortie, n);
    }

    Tete& playHead() { return tete; }

private:
    juce::AudioProcessorPlayer& lecteur;
    Studio& studio;
    Tete tete;
    juce::AudioBuffer<float> guitare;
    std::atomic<bool> enPause { false };
    std::atomic<int> latenceCarte { 0 }, latencePlugin { 0 };
};
