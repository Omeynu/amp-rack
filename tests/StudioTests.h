#pragma once
#include "../src/Studio.h"

// Fait tourner le moteur bloc par bloc, sans carte son. Entrée = numéro d'échantillon, pour vérifier les positions.
struct Banc
{
    Studio s;
    std::vector<float> sortie;
    int n = 0;

    Banc() { s.preparer (1000.0); }

    float jouer (int blocs, std::function<float (int)> source, int taille = 10)
    {
        float dernier = 0;
        for (int b = 0; b < blocs; ++b)
        {
            std::vector<float> g ((size_t) taille), d ((size_t) taille);
            for (int i = 0; i < taille; ++i)
                g[(size_t) i] = d[(size_t) i] = source (n + i);
            const float* e[] { g.data() };
            float* o[] { g.data(), d.data() };
            const auto brut = g;
            const float* eb[] { brut.data() };
            juce::ignoreUnused (e);
            s.traiter (eb, 1, o, 2, taille);
            s.entretenir();
            sortie.insert (sortie.end(), g.begin(), g.end());
            n += taille;
            dernier = g.back();
        }
        return dernier;
    }
};

// Le moteur sur son propre fil, comme avec une carte son : l'interface, elle, reste sur le fil du test.
struct BancVivant : juce::Thread
{
    BancVivant() : juce::Thread ("carte son")
    {
        sortie.reserve (1 << 24);
        s.preparer (48000.0);
        s.demarrer();
        startThread();
    }

    ~BancVivant() override { arreter(); }
    void arreter() { stopThread (2000); s.arreter(); }
    void attendre (int blocs) { for (const auto fin = passes + blocs; passes < fin;) sleep (1); }

    void run() override
    {
        while (! threadShouldExit() && sortie.size() + 128 < sortie.capacity())
        {
            float g[128] {}, d[128] {};
            for (int i = 0; i < 128 && guitare; ++i)
                g[i] = d[i] = (entrance += 0.0001f * (0.25f - entrance)) * std::sin (juce::MathConstants<float>::twoPi * (float) ((passes * 128 + i) % 120) / 120);
            const float* e[] { g };
            float* o[] { g, d };
            s.traiter (e, 1, o, 2, 128);
            sortie.insert (sortie.end(), g, g + 128);
            ++passes;
            if (passes % 8 == 0)
                sleep (1);
        }
    }

    // Plus grand écart entre deux échantillons voisins.
    float saut() const
    {
        float m = 0;
        for (size_t i = 1; i < sortie.size(); ++i)
            m = juce::jmax (m, std::abs (sortie[i] - sortie[i - 1]));
        return m;
    }

    Studio s;
    std::vector<float> sortie;
    float entrance = 0; // la guitare entre en douceur
    std::atomic<int> passes { 0 };
    std::atomic<bool> guitare { false }; // un sinus d'amplitude 0,25 en phase avec boucleSinus (4800, 40)
};

// Boucle toute faite : un sinus d'amplitude 0,5 qui se raccorde. Pente la plus forte : 0,5 * 2 pi * cycles / longueur.
inline std::unique_ptr<Boucle> boucleSinus (int longueur, int cycles, int tailleBloc)
{
    auto b = std::make_unique<Boucle>();
    b->nom = "Sinus";
    b->longueur = longueur;
    b->volume = 1.0f;
    b->prises.push_back (std::make_shared<Prise> (tailleBloc));
    b->prises[0]->reserver (longueur + 1);
    for (int i = 0; i < longueur; ++i)
        b->prises[0]->a (i)[0] = b->prises[0]->a (i)[1] = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * cycles * i / longueur);
    return b;
}
