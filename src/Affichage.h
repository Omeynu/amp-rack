#pragma once
#include <juce_data_structures/juce_data_structures.h>

// Choix du menu « Affichage », gardés d'une fois sur l'autre.
struct Affichage
{
    enum Contenu { iconeEtNom, iconeSeule, nomSeul };
    int style = 0, contenu = iconeEtNom, largeurPanneau = 300;
    bool petit = false, colonne = false, commandesEnBas = false, panneau = true, panneauADroite = false,
         compact = false, preset = true, niveaux = true, studio = false;

    void lire (const juce::PropertiesFile& r)
    {
        parcourir ([&] (const char* cle, auto& v) { v = (std::decay_t<decltype (v)>) r.getIntValue (juce::String ("affichage.") + cle, (int) v); });
        style = juce::jlimit (0, 3, style);
        contenu = juce::jlimit (0, 2, contenu);
        largeurPanneau = juce::jlimit (240, 480, largeurPanneau);
    }

    void ecrire (juce::PropertiesFile& r)
    {
        parcourir ([&] (const char* cle, auto& v) { r.setValue (juce::String ("affichage.") + cle, (int) v); });
    }

private:
    template <typename F>
    void parcourir (F&& f)
    {
        f ("style", style); f ("contenu", contenu); f ("largeurPanneau", largeurPanneau); f ("petit", petit); f ("colonne", colonne);
        f ("commandesEnBas", commandesEnBas); f ("panneau", panneau); f ("panneauADroite", panneauADroite);
        f ("compact", compact); f ("preset", preset); f ("niveaux", niveaux); f ("studio", studio);
    }
};
