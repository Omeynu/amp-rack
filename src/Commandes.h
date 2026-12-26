#pragma once
#include "Affichage.h"
#include "Style.h"

// Crêtes d'entrée et de sortie, de -60 à 0 dB ; rouge près de la saturation.
class Niveaux : public juce::Component, private juce::Timer
{
public:
    explicit Niveaux (juce::AudioDeviceManager& m) : entree (m.getInputLevelGetter()), sortie (m.getOutputLevelGetter())
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (24);
    }

    void visibilityChanged() override { if (isVisible()) startTimerHz (24); else stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const char* noms[] { "Entrée", "Sortie" };
        for (int i = 0; i < 2; ++i)
        {
            auto ligne = getLocalBounds().withSizeKeepingCentre (getWidth(), 36).removeFromTop (18 * (i + 1)).removeFromBottom (18);
            g.setColour (couleurs::discret);
            g.setFont (police (12.5f));
            g.drawText (juce::String::fromUTF8 (noms[i]), ligne.removeFromLeft (46), juce::Justification::centredLeft);
            const auto barre = ligne.withSizeKeepingCentre (ligne.getWidth(), 5).toFloat();
            g.setColour (couleurs::champ);
            g.fillRoundedRectangle (barre, 2.0f);
            g.setColour (vus[i] > 0.985f ? couleurs::sature : couleurs::accent);
            g.fillRoundedRectangle (barre.withWidth (barre.getWidth() * vus[i]), 2.0f);
        }
    }

private:
    static float position (double niveau)
    {
        return juce::jlimit (0.0f, 1.0f, juce::jmap (juce::Decibels::gainToDecibels ((float) niveau, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f));
    }

    void timerCallback() override
    {
        const float neufs[] { position (entree->getCurrentLevel()), position (sortie->getCurrentLevel()) };
        if (isShowing() && (std::abs (neufs[0] - vus[0]) > 0.004f || std::abs (neufs[1] - vus[1]) > 0.004f))
        {
            std::copy (std::begin (neufs), std::end (neufs), vus);
            repaint (getLocalBounds().withTrimmedLeft (46));
        }
    }

    juce::AudioDeviceManager::LevelMeter::Ptr entree, sortie;
    float vus[2] {};
};

// Rangée des commandes : preset en cours, niveaux, son, audio, affichage.
class Commandes : public juce::Component
{
public:
    static constexpr int hauteur = 50;

    explicit Commandes (juce::AudioDeviceManager& m) : niveaux (m)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &presets, &precedent, &suivant, &niveaux, &accordeur, &studio, &son, &audio, &affichage, &pleinEcran })
            addAndMakeVisible (c);
    }

    void montrerPreset (const juce::String& nom, const juce::String& plugin)
    {
        nomPreset = nom;
        nomPlugin = plugin;
        repaint();
    }

    void montrerSon (bool muet)
    {
        son.changer (muet ? icones::muet : icones::son, juce::String::fromUTF8 (muet ? "Son coupé" : "Son actif"));
        resized();
    }

    void montrerAccordeur (bool ouvert)
    {
        accordeur.teinte = ouvert ? std::optional (couleurs::accent) : std::nullopt;
        accordeur.repaint();
    }

    void appliquer (const Affichage& a)
    {
        debut = a.panneau && ! a.panneauADroite ? a.largeurPanneau : 0;
        for (auto* b : { &precedent, &suivant })
            b->setVisible (a.preset);
        niveaux.setVisible (a.niveaux);
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (couleurs::commandes);
        if (! precedent.isVisible())
            return;
        g.setColour (couleurs::champ);
        g.fillRoundedRectangle (cadre.toFloat(), 8.0f);
        auto zone = cadre.reduced (13, 0);
        g.setColour (couleurs::discret);
        g.setFont (police (13.5f));
        g.drawText (nomPlugin, zone.removeFromRight (largeurTexte (police (13.5f), nomPlugin) + 4), juce::Justification::centredRight);
        g.setColour (couleurs::texte);
        g.setFont (police (15.0f, true));
        g.drawText (nomPreset, zone.withTrimmedRight (8), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto zone = getLocalBounds().reduced (6, 8);
        presets.setBounds (zone.removeFromLeft (presets.largeur()));
        for (auto* b : { &pleinEcran, &affichage, &audio, &son, &studio, &accordeur })
        {
            b->setBounds (zone.removeFromRight (b->largeur()));
            zone.removeFromRight (2);
        }
        // Les flèches s'alignent sur le bord du plugin quand le panneau est à gauche.
        if (precedent.isVisible())
        {
            zone.setLeft (juce::jmax (zone.getX() + 10, juce::jmin (debut - 6, zone.getRight() - 300)));
            precedent.setBounds (zone.removeFromLeft (34));
            suivant.setBounds (zone.removeFromLeft (34));
            zone.removeFromLeft (6);
            cadre = zone.removeFromLeft (juce::jlimit (0, 290, zone.getWidth() - (niveaux.isVisible() && zone.getWidth() > 330 ? 150 : 0)));
        }
        niveaux.setBounds (zone.getWidth() > 110 ? zone.withTrimmedLeft (18).removeFromLeft (160) : juce::Rectangle<int>()); // pas de place : caché
    }

    BoutonIcone presets   { icones::liste, "Presets" },
                precedent { icones::precedent, juce::String::fromUTF8 ("Preset précédent"), false },
                suivant   { icones::suivant, "Preset suivant", false },
                accordeur { icones::accordeur, "Accordeur" },
                studio    { icones::studio, "Studio" },
                son       { icones::muet, juce::String::fromUTF8 ("Son coupé") },
                audio     { icones::audio, "Audio / MIDI" },
                affichage { icones::affichage, "Affichage" },
                pleinEcran { icones::pleinEcran, juce::String::fromUTF8 ("Plein écran (F11)"), false };

private:
    Niveaux niveaux;
    juce::Rectangle<int> cadre;
    juce::String nomPreset, nomPlugin;
    int debut = 0;
};
