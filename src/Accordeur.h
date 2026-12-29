#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Hauteur d'une corde et accordages.
namespace accordeur
{
    struct Accordage { const char* nom; std::vector<int> cordes; }; // notes MIDI, de la plus grave à la plus aiguë

    inline const std::vector<Accordage>& accordages()
    {
        static const std::vector<Accordage> liste {
            { "Chromatique", {} },
            { "Standard", { 40, 45, 50, 55, 59, 64 } },
            { "Drop D", { 38, 45, 50, 55, 59, 64 } },
            { "Demi-ton plus bas", { 39, 44, 49, 54, 58, 63 } },
            { "Drop C#", { 37, 44, 49, 54, 58, 63 } },
            { "Un ton plus bas", { 38, 43, 48, 53, 57, 62 } },
            { "Drop C", { 36, 43, 48, 53, 57, 62 } },
            { "Drop B", { 35, 42, 47, 52, 56, 61 } },
            { "DADGAD", { 38, 45, 50, 55, 57, 62 } },
            { "Open G", { 38, 43, 50, 55, 59, 62 } },
            { "7 cordes", { 35, 40, 45, 50, 55, 59, 64 } },
            { "7 cordes, drop A", { 33, 40, 45, 50, 55, 59, 64 } },
            { "8 cordes", { 30, 35, 40, 45, 50, 55, 59, 64 } },
            { "Basse 4 cordes", { 28, 33, 38, 43 } },
            { "Basse 5 cordes", { 23, 28, 33, 38, 43 } } };
        return liste;
    }

    inline juce::String nom (int note, bool octave = true) { return juce::MidiMessage::getMidiNoteName (note, true, octave, 4); }

    // « hauteur » en demi-tons MIDI, fractions comprises.
    inline double frequenceDe (double hauteur, double la) { return la * std::pow (2.0, (hauteur - 69.0) / 12.0); }

    struct Ecart { int note; double cents; };

    // Note visée : la corde la plus proche, ou le demi-ton le plus proche sans accordage.
    inline Ecart viser (double frequence, const std::vector<int>& cordes, double la)
    {
        const auto hauteur = 69.0 + 12.0 * std::log2 (frequence / la);
        auto note = juce::roundToInt (hauteur);
        if (! cordes.empty())
            note = *std::min_element (cordes.begin(), cordes.end(), [hauteur] (int a, int b) { return std::abs (a - hauteur) < std::abs (b - hauteur); });
        return { note, (hauteur - note) * 100.0 };
    }

    constexpr int comparees = 2048;
    constexpr double plusGrave = 29.0; // sous le si grave d'une basse à 5 cordes

    inline int reduction (double hz) { return juce::jmax (1, (int) (hz / 44100.0)); }
    inline int retardMax (double hz) { return (int) (hz / reduction (hz) / plusGrave); }
    inline int taille (double hz) { return (comparees + retardMax (hz) + 1) * reduction (hz); } // échantillons à fournir

    // Fréquence jouée, 0 si aucune note nette. Méthode YIN : le plus petit décalage auquel le son se répète.
    inline double frequence (const std::vector<float>& son, double hz)
    {
        const auto pas = reduction (hz), max = retardMax (hz);
        if (hz <= 0 || (int) son.size() < taille (hz))
            return 0;
        std::vector<float> x ((size_t) (comparees + max + 1));
        float moyenne = 0, energie = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            for (int k = 0; k < pas; ++k)
                x[i] += son[i * (size_t) pas + (size_t) k] / (float) pas;
            moyenne += x[i] / (float) x.size();
        }
        for (auto v : x)
            energie += (v - moyenne) * (v - moyenne);
        if (energie / (float) x.size() < 1.0e-7f) // -70 dB : bruit de fond
            return 0;

        std::vector<double> ecarts ((size_t) max + 2);
        double cumul = 0, meilleur = 0.1; // au-delà, le son ne se répète pas assez
        int retard = 0;
        for (int t = 1; t <= max + 1; ++t)
        {
            float s[4] {}; // quatre sommes : le compilateur les calcule ensemble
            for (int i = 0; i < comparees; i += 4)
                for (int k = 0; k < 4; ++k)
                {
                    const auto d = x[(size_t) (i + k)] - x[(size_t) (i + k + t)];
                    s[k] += d * d;
                }
            const auto ecart = ecarts[(size_t) t] = (double) s[0] + s[1] + s[2] + s[3];
            cumul += ecart;
            const auto relatif = cumul > 0 ? ecart * t / cumul : 1.0;
            if (relatif < meilleur && t <= max)
            {
                meilleur = relatif;
                retard = t;
            }
            else if (retard > 0 && relatif >= 0.1)
                break; // sorti du creux
        }
        if (retard < 2)
            return 0;
        const auto a = ecarts[(size_t) retard - 1], b = ecarts[(size_t) retard], c = ecarts[(size_t) retard + 1];
        const auto courbure = a - 2 * b + c;
        return hz / pas / (retard + (courbure > 0 ? 0.5 * (a - c) / courbure : 0.0));
    }
}
