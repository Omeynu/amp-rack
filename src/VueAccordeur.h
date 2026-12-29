#pragma once
#include "Accordeur.h"
#include "Audio.h"
#include "Style.h"

// Accordeur affiché à la place du plugin ; la guitare est coupée tant qu'il est visible.
class VueAccordeur : public juce::Component, private juce::Timer
{
public:
    VueAccordeur (SortieAudio& s, juce::PropertiesFile& r) : sortie (s), reglages (r)
    {
        int id = 0;
        for (auto& a : accordeur::accordages())
            accordage.addItem (juce::String::fromUTF8 (a.nom), ++id);
        accordage.setSelectedId (juce::jlimit (1, id, reglages.getIntValue ("accordeur.accordage", 1)), juce::dontSendNotification);
        for (int la = 430; la <= 450; ++la)
            reference.addItem ("A = " + juce::String (la) + " Hz", la);
        reference.setSelectedId (juce::jlimit (430, 450, reglages.getIntValue ("accordeur.la", 440)), juce::dontSendNotification);
        accordage.setTitle ("Accordage");
        reference.setTitle (juce::String::fromUTF8 ("Référence du la"));
        accordage.onChange = [this] { reglages.setValue ("accordeur.accordage", accordage.getSelectedId()); oublier(); };
        reference.onChange = [this] { reglages.setValue ("accordeur.la", reference.getSelectedId()); oublier(); };
        fermer.onClick = [this] { if (surFermer) surFermer(); };
        for (auto* c : std::initializer_list<juce::Component*> { &accordage, &reference, &fermer })
            addAndMakeVisible (c);
    }

    std::function<void()> surFermer;

    void visibilityChanged() override
    {
        if (isVisible())
        {
            son.clear();
            oublier();
            startTimerHz (images);
        }
        else
            stopTimer();
        sortie.accorder (isVisible());
    }

    void resized() override
    {
        auto haut = getLocalBounds().reduced (24, 18).removeFromTop (34);
        fermer.setBounds (haut.removeFromRight (fermer.largeur()));
        accordage.setBounds (haut.removeFromLeft (190));
        haut.removeFromLeft (8);
        reference.setBounds (haut.removeFromLeft (130));
    }

    void paint (juce::Graphics& g) override
    {
        auto zone = getLocalBounds().withTrimmedTop (62).reduced (24, 0).withTrimmedBottom (18);
        const auto h = zone.getHeight();
        const auto hCordes = cordes().empty() ? 0 : juce::jlimit (56, 150, h * 26 / 100);
        const auto hCadran = juce::jlimit (64, 132, h * 24 / 100), hTexte = 62;
        const auto hNote = juce::jlimit (80, 230, h - hCordes - hCadran - hTexte - 16);
        zone = zone.withSizeKeepingCentre (juce::jmin (860, zone.getWidth()), juce::jmin (h, hNote + hCadran + hTexte + hCordes + 16));

        dessinerNote (g, zone.removeFromTop (hNote));
        dessinerCadran (g, zone.removeFromTop (hCadran).toFloat());
        auto texte = zone.removeFromTop (hTexte).withTrimmedTop (8);
        if (note >= 0)
        {
            const auto ecart = juce::roundToInt (cents);
            g.setColour (juste() ? couleurJuste() : couleurs::texte);
            g.setFont (police (19.0f, true));
            g.drawText (juste() ? juce::String ("Juste") : juce::String (ecart > 0 ? "+" : "") + juce::String (ecart) + juce::String::fromUTF8 (ecart > 0 ? " cents, détends la corde" : " cents, tends la corde"),
                        texte.removeFromTop (28), juce::Justification::centred);
            g.setColour (couleurs::discret);
            g.setFont (police (16.0f));
            g.drawText (hertz (note + cents / 100.0) + ", cible " + hertz (note), texte, juce::Justification::centred);
        }
        zone.removeFromTop (16);
        if (hCordes > 0)
            dessinerCordes (g, zone.removeFromTop (hCordes).toFloat());
    }

private:
    static constexpr int images = 40; // par seconde ; une analyse toutes les deux images

    const std::vector<int>& cordes() const { return accordeur::accordages()[(size_t) accordage.getSelectedId() - 1].cordes; }
    juce::String hertz (double hauteur) const { return juce::String (accordeur::frequenceDe (hauteur, reference.getSelectedId()), 1).replaceCharacter ('.', ',') + " Hz"; }
    bool juste() const { return note >= 0 && std::abs (cents) < 3.0; }
    static juce::Colour couleurJuste() { return juce::Colour (couleurs::texte.getPerceivedBrightness() > 0.5f ? 0xff74e08f : 0xff0f6b34); }

    // La lettre reste centrée ; dièse et octave se posent à sa droite.
    void dessinerNote (juce::Graphics& g, juce::Rectangle<int> zone)
    {
        if (note < 0)
        {
            g.setColour (couleurs::discret);
            g.setFont (police (26.0f, true));
            g.drawText ("Joue une corde", zone, juce::Justification::centred);
            return;
        }
        const auto nom = accordeur::nom (note);
        const auto taille = (float) zone.getHeight() * 0.95f;
        const auto grande = police (taille, true), petite = police (taille * 0.3f, true);
        const auto x = zone.getCentreX() + largeurTexte (grande, nom.substring (0, 1)) / 2 + 6;
        g.setColour (juste() ? couleurJuste() : couleurs::texte);
        g.setFont (grande);
        g.drawText (nom.substring (0, 1), zone, juce::Justification::centred, false);
        g.setFont (petite);
        const auto cote = zone.withLeft (x).withSizeKeepingCentre (zone.getRight() - x, (int) (taille * 0.72f));
        if (nom.containsChar ('#'))
            g.drawText ("#", cote, juce::Justification::topLeft, false);
        g.setColour (couleurs::discret);
        g.drawText (accordeur::nom (note).retainCharacters ("0123456789"), cote, juce::Justification::bottomLeft, false);
    }

    // Comme un cadran de radio : les notes défilent sous un repère fixe, la note visée tombe dessus quand la corde est juste.
    void dessinerCadran (juce::Graphics& g, juce::Rectangle<float> zone)
    {
        g.setColour (couleurs::champ);
        g.fillRoundedRectangle (zone, 12.0f);

        const auto centre = zone.getCentreX(), parCent = zone.getWidth() / 250.0f;
        const auto repere = juste() ? couleurJuste() : couleurs::accent;
        if (juste())
        {
            g.setGradientFill (juce::ColourGradient (repere.withAlpha (0.38f), centre, 0, repere.withAlpha (0.0f), centre + zone.getWidth() * 0.3f, 0, true));
            g.fillRoundedRectangle (zone, 12.0f);
        }

        const auto milieu = affichee * 100.0;
        g.setFont (police (zone.getHeight() * 0.27f, true));
        for (auto c = (int) std::ceil ((milieu - 122.0) / 10.0) * 10; c <= milieu + 122.0; c += 10)
        {
            const auto x = centre + (float) (c - milieu) * parCent;
            const auto bord = juce::jlimit (0.0f, 1.0f, (zone.getWidth() / 2 - std::abs (x - centre)) / (zone.getWidth() * 0.16f)); // s'efface aux bords
            const auto estNote = c % 100 == 0;
            const auto visee = estNote && c / 100 == note;
            g.setColour ((visee ? couleurs::texte : estNote ? couleurs::discret : couleurs::eteint).withMultipliedAlpha (bord * (note < 0 ? 0.5f : 1.0f)));
            const auto haut = zone.getHeight() * (estNote ? 0.34f : c % 50 == 0 ? 0.26f : 0.16f);
            g.fillRoundedRectangle (x - (estNote ? 1.5f : 0.75f), zone.getY() + 10, estNote ? 3.0f : 1.5f, haut, 0.75f);
            if (estNote && note >= 0)
                g.drawText (accordeur::nom (c / 100), juce::Rectangle<float> (90.0f, zone.getHeight() * 0.4f).withCentre ({ x, zone.getBottom() - zone.getHeight() * 0.27f }), juce::Justification::centred, false);
        }

        if (note < 0)
            return;
        // Le repère s'arrête au-dessus du nom de la note.
        juce::Path fleche;
        fleche.addTriangle (centre - 8, zone.getY() - 1, centre + 8, zone.getY() - 1, centre, zone.getY() + 10);
        g.setColour (repere);
        g.fillPath (fleche);
        g.fillRoundedRectangle (centre - 1.5f, zone.getY(), 3.0f, zone.getHeight() * 0.52f, 1.5f);
    }

    // Les cordes de l'accordage, à leur grosseur ; celle qui est visée vibre.
    void dessinerCordes (juce::Graphics& g, juce::Rectangle<float> zone)
    {
        const auto& liste = cordes();
        const auto pas = juce::jmin (86.0f, zone.getWidth() / (float) liste.size());
        const auto debut = zone.getCentreX() - pas * (float) (liste.size() - 1) / 2;
        g.setFont (police (17.0f, true));
        for (size_t i = 0; i < liste.size(); ++i)
        {
            const auto x = debut + pas * (float) i;
            const auto visee = liste[i] == note;
            const auto grosseur = juce::jlimit (1.2f, 5.5f, 5.5f - (float) (liste[i] - 28) * 0.12f);
            const auto haut = zone.getY(), longueur = zone.getHeight() - 32;
            const auto ampleur = visee && silences == 0 ? 4.0f * std::sin ((float) image * 2.2f) : 0.0f;
            juce::Path corde;
            corde.startNewSubPath (x, haut);
            corde.quadraticTo (x + ampleur * 2, haut + longueur / 2, x, haut + longueur);
            const auto couleur = visee ? (juste() ? couleurJuste() : couleurs::accent) : couleurs::eteint;
            g.setGradientFill (juce::ColourGradient (couleur.withMultipliedAlpha (visee ? 0.35f : 0.1f), x, haut, couleur, x, haut + longueur * 0.6f, false));
            g.strokePath (corde, juce::PathStrokeType (grosseur));
            g.setColour (visee ? couleur : couleurs::discret);
            g.drawText (accordeur::nom (liste[i]), juce::Rectangle<float> (pas, 26).withCentre ({ x, zone.getBottom() - 13 }), juce::Justification::centred, false);
        }
    }

    void oublier()
    {
        note = -1;
        repaint();
    }

    void timerCallback() override
    {
        if (++image % 2 == 0)
            analyser();
        if (note < 0)
            return;
        const auto cible = note + cents / 100.0;
        affichee += 0.3 * (cible - affichee);
        repaint (getLocalBounds().withTrimmedTop (60));
    }

    void analyser()
    {
        const auto hz = sortie.frequence();
        if (hz <= 0)
            return;
        son.resize ((size_t) accordeur::taille (hz)); // glisse : les plus anciens sortent
        for (float neufs[1024]; const auto n = sortie.lireGuitare (neufs, 1024);)
        {
            std::move (son.begin() + n, son.end(), son.begin());
            std::copy_n (neufs, n, son.end() - n);
        }

        const auto f = accordeur::frequence (son, hz);
        if (f <= 0)
        {
            if (note >= 0 && ++silences > 30) // la dernière note reste lisible 1,5 s
                oublier();
            return;
        }
        const auto vise = accordeur::viser (f, cordes(), reference.getSelectedId());
        cents = vise.note == note && silences == 0 ? cents + 0.35 * (vise.cents - cents) : vise.cents; // l'aiguille ne tremble pas
        if (note < 0)
            affichee = vise.note + cents / 100.0;
        note = vise.note;
        silences = 0;
    }

    SortieAudio& sortie;
    juce::PropertiesFile& reglages;
    juce::ComboBox accordage, reference;
    BoutonIcone fermer { icones::croix, "Fermer" };
    std::vector<float> son;
    int note = -1, silences = 0, image = 0;
    double cents = 0, affichee = 45; // hauteur sous le repère, en demi-tons
};
