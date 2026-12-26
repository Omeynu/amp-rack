#pragma once
#include "Affichage.h"
#include "Icones.h"
#include "Style.h"

// Un plugin par onglet, en ligne ou en colonne. L'ordre se change en glissant.
class Onglets : public juce::Component
{
public:
    struct Entree { juce::String cle, nom; juce::Image icone; };

    std::function<void (const juce::String& cle)> surChoix;

    explicit Onglets (juce::PropertiesFile& r) : reglages (r) {}

    void definir (const std::vector<Entree>& entrees)
    {
        onglets.clear();
        for (auto& e : entrees)
        {
            onglets.push_back (std::make_unique<Onglet> (*this, e));
            addAndMakeVisible (*onglets.back());
        }
        const auto ordre = juce::StringArray::fromLines (reglages.getValue ("ordre"));
        const auto rang = [&] (auto& o) { const auto i = ordre.indexOf (o->entree.cle); return i < 0 ? ordre.size() : i; };
        std::stable_sort (onglets.begin(), onglets.end(), [&] (auto& a, auto& b) { return rang (a) < rang (b); });
        recolorerIcones();
        activer (actif);
        resized();
    }

    void activer (const juce::String& cle)
    {
        actif = cle;
        for (auto& o : onglets)
            o->setToggleState (o->entree.cle == cle, juce::dontSendNotification);
    }

    void appliquer (const Affichage& a)
    {
        aff = a;
        if (cadreIcones != couleurs::bord) // sinon chaque pixel serait recalculé à chaque réglage, largeur du panneau comprise
            recolorerIcones();
        resized();
        repaint();
    }

    // Hauteur de la ligne, ou largeur de la colonne.
    int epaisseur() const
    {
        if (aff.colonne)
            return aff.contenu == Affichage::nomSeul ? 132 : aff.petit ? 50 : 76;
        return aff.contenu == Affichage::nomSeul ? 40 : aff.petit ? 46 : aff.contenu == Affichage::iconeSeule ? 60 : 82;
    }

    void paint (juce::Graphics& g) override { g.fillAll (couleurs::barre); }

    void resized() override
    {
        if (onglets.empty())
            return;
        const auto n = (int) onglets.size();
        if (aff.colonne)
        {
            const auto h = juce::jmin (76, getHeight() / n);
            for (int i = 0; i < n; ++i)
                onglets[(size_t) i]->setBounds (0, i * h, getWidth(), h);
            return;
        }

        // L'espace libre, ou manquant, est réparti également.
        int total = 0;
        for (auto& o : onglets)
            total += o->largeurVoulue();
        float x = 0;
        for (auto& o : onglets)
        {
            const auto l = juce::jmax (24.0f, (float) o->largeurVoulue() + (float) (getWidth() - total) / (float) n);
            o->setBounds (juce::Rectangle<float> (x, 0, l, (float) getHeight()).toNearestInt());
            x += l;
        }
    }

private:
    struct Onglet : juce::Button
    {
        Onglet (Onglets& b, const Entree& e) : juce::Button (e.nom), entree (e), icone (e.icone), barre (b)
        {
            setTooltip (e.nom);
            onClick = [this] { if (barre.surChoix) barre.surChoix (juce::String (entree.cle)); };
        }

        bool enLigne() const { return barre.aff.petit && ! barre.aff.colonne; }

        int largeurVoulue() const
        {
            const auto texte = largeurTexte (police (13.5f), entree.nom);
            switch (barre.aff.contenu)
            {
                case Affichage::iconeSeule: return (barre.aff.petit ? 26 : 40) + 16;
                case Affichage::nomSeul:    return texte + 16;
                default:                    return enLigne() ? 24 + 6 + texte + 12 : juce::jmax (40, texte) + 10;
            }
        }

        void paintButton (juce::Graphics& g, bool survol, bool) override
        {
            const auto choisi = getToggleState(), colonne = barre.aff.colonne;
            const auto nomVisible = barre.aff.contenu != Affichage::iconeSeule && ! (colonne && barre.aff.petit && barre.aff.contenu == Affichage::iconeEtNom);
            const auto iconeVisible = barre.aff.contenu != Affichage::nomSeul;
            if (choisi || survol)
            {
                g.setColour (choisi ? couleurs::choisi : couleurs::champ);
                g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f, 4.0f), 10.0f);
            }

            const auto deuxLignes = colonne && nomVisible && largeurTexte (police (13.5f), entree.nom) > getWidth();
            auto zone = getLocalBounds().reduced (3, 0);
            auto justification = juce::Justification::centred;
            if (iconeVisible)
            {
                auto cote = juce::jmin (barre.aff.petit ? 26 : 40, getWidth() - 6, getHeight() - (deuxLignes ? 34 : nomVisible && ! enLigne() ? 24 : 6));
                juce::Rectangle<int> place;
                if (enLigne() && nomVisible)
                {
                    cote = juce::jmin (24, cote);
                    const auto libre = juce::jmax (0, zone.getWidth() - cote - 6 - largeurTexte (police (13.5f), entree.nom));
                    zone.removeFromLeft (libre / 2);
                    place = zone.removeFromLeft (cote).withSizeKeepingCentre (cote, cote);
                    zone.removeFromLeft (6);
                    justification = juce::Justification::centredLeft;
                }
                else if (nomVisible)
                {
                    zone = zone.withSizeKeepingCentre (zone.getWidth(), cote + (deuxLignes ? 32 : 20));
                    place = zone.removeFromTop (cote).withSizeKeepingCentre (cote, cote);
                }
                else
                    place = zone.withSizeKeepingCentre (cote, cote);
                dessinerIcone (g, place.toFloat(), choisi || survol ? 1.0f : 0.85f);
            }
            if (nomVisible)
            {
                g.setColour (choisi ? couleurs::surChoisi : couleurs::discret);
                g.setFont (police (13.5f));
                g.drawFittedText (entree.nom, zone, justification, deuxLignes ? 2 : 1, 0.8f);
            }

            if (hasKeyboardFocus (true))
            {
                g.setColour (couleurs::texte);
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (3.5f, 4.5f), 10.0f, 1.0f);
            }
        }

        void dessinerIcone (juce::Graphics& g, juce::Rectangle<float> r, float opacite)
        {
            if (icone.isValid())
            {
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                g.setOpacity (opacite);
                g.drawImage (icone, r, juce::RectanglePlacement::centred);
                return;
            }
            g.setColour (couleurs::champ.withMultipliedAlpha (opacite));
            g.fillRoundedRectangle (r, r.getWidth() * 0.22f);
            g.setColour (couleurs::texte.withMultipliedAlpha (opacite));
            g.setFont (police (r.getHeight() * 0.55f, true));
            g.drawText (entree.nom.substring (0, 1), r, juce::Justification::centred);
        }

        void mouseDown (const juce::MouseEvent& e) override { glisse = false; juce::Button::mouseDown (e); }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            glisse = glisse || e.getDistanceFromDragStart() > 10;
            if (glisse)
                barre.deplacer (*this, e.getEventRelativeTo (&barre).getPosition());
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! glisse)
                return juce::Button::mouseUp (e);
            setState (buttonNormal); // un déplacement n'ouvre pas le plugin
            barre.retenirOrdre();
        }

        Entree entree;
        juce::Image icone; // recolorée selon le style
        Onglets& barre;
        bool glisse = false;
    };

    void recolorerIcones()
    {
        cadreIcones = couleurs::bord;
        for (auto& o : onglets)
            o->icone = recolorer (o->entree.icone, couleurs::bord);
    }

    void deplacer (const Onglet& o, juce::Point<int> souris)
    {
        const auto ici = std::find_if (onglets.begin(), onglets.end(), [&] (auto& p) { return p.get() == &o; });
        const auto depuis = std::distance (onglets.begin(), ici);
        const auto vers = std::count_if (onglets.begin(), onglets.end(), [&] (auto& p)
        {
            const auto centre = p->getBounds().getCentre();
            return p.get() != &o && (aff.colonne ? centre.y < souris.y : centre.x < souris.x);
        });
        if (vers < depuis)
            std::rotate (onglets.begin() + vers, onglets.begin() + depuis, onglets.begin() + depuis + 1);
        else if (vers > depuis)
            std::rotate (onglets.begin() + depuis, onglets.begin() + depuis + 1, onglets.begin() + vers + 1);
        resized();
    }

    void retenirOrdre()
    {
        juce::StringArray ordre;
        for (auto& o : onglets)
            ordre.add (o->entree.cle);
        reglages.setValue ("ordre", ordre.joinIntoString ("\n"));
    }

    juce::PropertiesFile& reglages;
    Affichage aff;
    juce::Colour cadreIcones; // celui des icônes affichées
    juce::String actif;
    std::vector<std::unique_ptr<Onglet>> onglets;
};
