#pragma once
#include "Style.h"

// Panneau « Audio Settings » d'un Archetype : deux colonnes, libellés au-dessus des champs, cases à cocher.
namespace reglages
{
    const juce::Colour entete { 0xff1e1e1e }, corps { 0xff2e2e2e }, creux { 0xff121212 }, libelle { 0xffcdcdcd }, eteint { 0xff616161 };

    // Toujours sombre, comme l'original, quel que soit le style de Rack.
    struct Allure : Style
    {
        Allure()
        {
            setColour (juce::PopupMenu::backgroundColourId, entete);
            setColour (juce::PopupMenu::textColourId, libelle);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, corps);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::ScrollBar::thumbColourId, libelle);
            setColour (juce::TextButton::textColourOffId, juce::Colour (0xffdddddd));
        }

        void drawComboBox (juce::Graphics& g, int l, int h, bool, int, int, int, int, juce::ComboBox& c) override
        {
            fond (g, c, l, h);
            icones::dessiner (g, icones::bas, { (float) l - 26, (float) h / 2 - 7, 14, 14 }, juce::Colour (0xff8a8a8a));
        }

        void positionComboBoxText (juce::ComboBox& c, juce::Label& texte) override
        {
            texte.setBounds (5, 0, c.getWidth() - 34, c.getHeight());
            texte.setFont (police (14.5f));
            texte.setMinimumHorizontalScale (1.0f);
            texte.setColour (juce::Label::textColourId, libelle);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool survol, bool) override
        {
            if (b.getName() != "TEST") // simple texte au bout du libellé, comme l'original
                fond (g, b, b.getWidth(), b.getHeight(), survol);
            else if (b.hasKeyboardFocus (true) || survol)
                g.fillAll (creux);
        }

        static void fond (juce::Graphics& g, const juce::Component& c, int l, int h, bool survol = false)
        {
            const juce::Rectangle<float> r (0, 0, (float) l, (float) h);
            g.setColour (survol ? creux.brighter (0.08f) : creux);
            g.fillRoundedRectangle (r, 5.0f);
            if (c.hasKeyboardFocus (true))
            {
                g.setColour (juce::Colours::white);
                g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
            }
        }
    };

    struct Case : juce::ToggleButton
    {
        using juce::ToggleButton::ToggleButton;

        void paintButton (juce::Graphics& g, bool survol, bool) override
        {
            const auto coche = getToggleState();
            const auto carre = juce::Rectangle<float> (12, (float) getHeight() / 2 - 8, 16, 16);
            g.setColour (coche ? juce::Colours::white : survol || hasKeyboardFocus (true) ? libelle : eteint);
            if (coche)
            {
                g.fillRoundedRectangle (carre, 3.0f);
                icones::dessiner (g, "M4 9.5l3.5 3.5L14 5.5", carre, creux);
                if (hasKeyboardFocus (true))
                    g.drawRoundedRectangle (carre.expanded (2.5f), 5.0f, 1.0f);
            }
            else
                g.drawRoundedRectangle (carre.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (coche ? libelle : juce::Colour (0xff8a8a8a));
            g.setFont (police (14.5f));
            g.drawText (getButtonText(), getLocalBounds().withTrimmedLeft (38).withTrimmedRight (8), juce::Justification::centredLeft);
        }
    };

    // Cadre sombre contenant des cases, avec défilement au besoin.
    class Cadre : public juce::Component
    {
    public:
        Cadre()
        {
            vue.setViewedComponent (&contenu, false);
            vue.setScrollBarsShown (true, false);
            vue.setScrollBarThickness (7);
            addAndMakeVisible (vue);
        }

        void vider() { cases.clear(); }

        void ajouter (const juce::String& nom, bool coche, std::function<void (bool)> action)
        {
            auto& c = cases.emplace_back (std::make_unique<Case> (nom));
            c->setToggleState (coche, juce::dontSendNotification);
            c->onClick = [brut = c.get(), action]
            {
                // Différé : l'action peut reconstruire la liste, donc détruire la case en plein clic.
                juce::MessageManager::callAsync ([action, etat = brut->getToggleState()] { action (etat); });
            };
            contenu.addAndMakeVisible (*c);
            resized();
        }

        juce::String vide;

        void paint (juce::Graphics& g) override
        {
            g.setColour (creux);
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
            if (cases.empty())
            {
                g.setColour (juce::Colour (0xff8a8a8a));
                g.setFont (police (14.0f));
                g.drawText (vide, getLocalBounds().reduced (12, 0).removeFromTop (34), juce::Justification::centredLeft);
            }
        }

        void resized() override
        {
            vue.setBounds (getLocalBounds().reduced (0, 3));
            const auto l = getWidth() - ((int) cases.size() * 30 > vue.getHeight() ? 9 : 0);
            contenu.setSize (l, (int) cases.size() * 30);
            int y = 0;
            for (auto& c : cases)
            {
                c->setBounds (0, y, l, 30);
                y += 30;
            }
        }

    private:
        juce::Viewport vue;
        juce::Component contenu;
        std::vector<std::unique_ptr<Case>> cases;
    };
}

// Fenêtre sans cadre : posé dans Rack, le panneau passerait sous l'interface native du plugin.
class Reglages : public juce::Component, private juce::ChangeListener
{
public:
    explicit Reglages (juce::AudioDeviceManager& m) : manager (m)
    {
        setLookAndFeel (&allure);
        setTitle (juce::String::fromUTF8 ("Réglages audio"));
        for (auto* c : std::initializer_list<juce::Component*> { &fermer, &pilote, &appareil, &sortie, &frequence, &tampon, &essai, &panneau, &relance, &entrees, &sorties, &midi })
            addAndMakeVisible (c);
        midi.vide = juce::String::fromUTF8 ("Aucun appareil branché");
        entrees.vide = sorties.vide = juce::String::fromUTF8 ("Aucune interface ouverte");

        fermer.teinte = juce::Colours::white;
        fermer.onClick = [this] { quitter(); };
        pilote.onChange = [this] { erreur.clear(); manager.setCurrentAudioDeviceType (pilote.getText(), true); relire(); };
        appareil.onChange = [this] { modifier ([this] (auto& s)
        {
            s.inputDeviceName = nomChoisi (appareil);
            s.useDefaultInputChannels = true;
            if (! separes()) { s.outputDeviceName = s.inputDeviceName; s.useDefaultOutputChannels = true; }
        }); };
        sortie.onChange = [this] { modifier ([this] (auto& s) { s.outputDeviceName = nomChoisi (sortie); s.useDefaultOutputChannels = true; }); };
        frequence.onChange = [this] { modifier ([this] (auto& s) { s.sampleRate = frequence.getSelectedId(); }); };
        tampon.onChange = [this] { modifier ([this] (auto& s) { s.bufferSize = tampon.getSelectedId(); }); };
        essai.onClick = [this] { manager.playTestSound(); };
        relance.onClick = [this] { rouvrir(); };
        panneau.onClick = [this]
        {
            // Le pilote peut changer fréquence ou tampon : on rouvre l'interface pour les relire.
            if (auto* d = manager.getCurrentAudioDevice(); d != nullptr && d->showControlPanel())
                rouvrir();
        };

        manager.addChangeListener (this);
        setWantsKeyboardFocus (true);
        setSize (518, 540);
        relire();
    }

    ~Reglages() override
    {
        manager.removeChangeListener (this);
        setLookAndFeel (nullptr);
    }

    std::function<void()> surFermeture;
    std::function<bool (const juce::KeyPress&)> surTouche; // les raccourcis du studio restent actifs ici

    void paint (juce::Graphics& g) override
    {
        const auto zone = getLocalBounds().toFloat();
        g.setColour (reglages::corps);
        g.fillRoundedRectangle (zone, 12.0f);
        juce::Path haut;
        haut.addRoundedRectangle (0, 0, zone.getWidth(), 48, 12.0f, 12.0f, true, true, false, false);
        g.setColour (reglages::entete);
        g.fillPath (haut);
        g.setColour (juce::Colours::black);
        g.fillRect (0, 48, getWidth(), 2);
        g.setColour (juce::Colours::white);
        g.setFont (police (17.0f));
        g.drawText (getTitle(), 20, 0, 300, 48, juce::Justification::centredLeft);

        g.setColour (reglages::creux);
        for (auto y : { 134, 312 })
            g.fillRect (16, y, getWidth() - 32, 2);

        g.setColour (reglages::libelle);
        g.setFont (police (14.5f));
        for (auto& [x, y, texte] : libelles)
            g.drawText (texte, x + 3, y, colonne - 3, 20, juce::Justification::centredLeft);

        g.setColour (erreur.isEmpty() ? juce::Colour (0xff9a9a9a) : juce::Colour (0xffff7a66));
        g.setFont (police (13.5f));
        g.drawFittedText (erreur.isEmpty() ? latence : erreur, 19, 498, getWidth() - 38, 34, juce::Justification::centredLeft, 2);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (zone.reduced (0.5f), 12.0f, 1.0f);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::escapeKey)
            return surTouche && surTouche (k);
        quitter();
        return true;
    }

    void mouseDown (const juce::MouseEvent& e) override { deplacement.startDraggingComponent (this, e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (e.getMouseDownY() < 48) deplacement.dragComponent (this, e, nullptr); }

private:
    static constexpr int colonne = 231, gauche = 16, droite = 270;

    void quitter() { juce::MessageManager::callAsync ([f = surFermeture] { if (f) f(); }); }

    bool separes() const
    {
        const auto* type = manager.getCurrentDeviceTypeObject();
        return type != nullptr && type->hasSeparateInputsAndOutputs();
    }

    static juce::String nomChoisi (const juce::ComboBox& c) { return c.getSelectedId() == 1 ? juce::String() : c.getText(); }

    void rouvrir()
    {
        erreur.clear();
        manager.closeAudioDevice();
        manager.restartLastAudioDevice();
        relire();
    }

    template <typename F>
    void modifier (F&& changement)
    {
        auto config = manager.getAudioDeviceSetup();
        changement (config);
        erreur = manager.setAudioDeviceSetup (config, true);
        relire(); // en cas de refus, les champs reviennent à la config réelle
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { relire(); }

    void remplirAppareils (juce::ComboBox& liste, bool pourEntree, const juce::String& actuel)
    {
        liste.clear (juce::dontSendNotification);
        liste.addItem ("Aucune", 1);
        if (auto* type = manager.getCurrentDeviceTypeObject())
        {
            const auto noms = type->getDeviceNames (pourEntree);
            for (int i = 0; i < noms.size(); ++i)
                liste.addItem (noms[i], i + 2);
            liste.setSelectedId (actuel.isEmpty() ? 1 : noms.indexOf (actuel) + 2, juce::dontSendNotification);
        }
    }

    // Deux canaux au plus : en cocher un troisième libère le premier.
    void remplirCanaux (reglages::Cadre& cadre, const juce::StringArray& noms, juce::BigInteger actifs, bool entree)
    {
        cadre.vider();
        for (int i = 0; i < noms.size(); ++i)
            cadre.ajouter (noms[i], actifs[i], [moi = SafePointer<Reglages> (this), i, entree] (bool coche)
            {
                if (moi == nullptr)
                    return;
                auto* d = moi->manager.getCurrentAudioDevice();
                if (d == nullptr)
                    return;
                auto canaux = entree ? d->getActiveInputChannels() : d->getActiveOutputChannels();
                if (coche && canaux.countNumberOfSetBits() >= 2)
                    canaux.clearBit (canaux.findNextSetBit (0));
                canaux.setBit (i, coche);
                moi->modifier ([&] (auto& s)
                {
                    (entree ? s.useDefaultInputChannels : s.useDefaultOutputChannels) = false;
                    (entree ? s.inputChannels : s.outputChannels) = canaux;
                });
            });
        cadre.repaint();
    }

    void relire()
    {
        const auto config = manager.getAudioDeviceSetup();
        pilote.clear (juce::dontSendNotification);
        int id = 0;
        for (auto* t : manager.getAvailableDeviceTypes())
            pilote.addItem (t->getTypeName(), ++id);
        pilote.setText (manager.getCurrentAudioDeviceType(), juce::dontSendNotification);
        remplirAppareils (appareil, true, config.inputDeviceName);
        remplirAppareils (sortie, false, config.outputDeviceName);

        auto* d = manager.getCurrentAudioDevice();
        for (auto* c : { &frequence, &tampon })
        {
            c->clear (juce::dontSendNotification);
            c->setEnabled (d != nullptr);
        }
        remplirCanaux (entrees, d != nullptr ? d->getInputChannelNames() : juce::StringArray(), d != nullptr ? d->getActiveInputChannels() : juce::BigInteger(), true);
        remplirCanaux (sorties, d != nullptr ? d->getOutputChannelNames() : juce::StringArray(), d != nullptr ? d->getActiveOutputChannels() : juce::BigInteger(), false);
        essai.setEnabled (d != nullptr);
        panneau.setEnabled (d != nullptr && d->hasControlPanel());
        latence = juce::String::fromUTF8 (d != nullptr ? "" : "Aucune interface audio ouverte.");
        if (d != nullptr)
        {
            const auto hz = d->getCurrentSampleRate();
            const auto ms = [hz] (int n) { return juce::String (hz > 0 ? n * 1000.0 / hz : 0.0, 1).replaceCharacter ('.', ',') + " ms"; };
            for (auto f : d->getAvailableSampleRates())
                frequence.addItem (juce::String (juce::roundToInt (f)) + " Hz", juce::roundToInt (f));
            frequence.setSelectedId (juce::roundToInt (hz), juce::dontSendNotification);
            for (auto n : d->getAvailableBufferSizes())
                tampon.addItem (juce::String::fromUTF8 ("%d échantillons (").replace ("%d", juce::String (n)) + ms (n) + ")", n);
            tampon.setSelectedId (d->getCurrentBufferSizeSamples(), juce::dontSendNotification);
            if (const auto total = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples(); total > 0)
                latence = juce::String::fromUTF8 ("Latence annoncée par le pilote : ") + ms (total);
        }

        midi.vider();
        for (auto& a : juce::MidiInput::getAvailableDevices())
            midi.ajouter (a.name, manager.isMidiInputDeviceEnabled (a.identifier), [moi = SafePointer<Reglages> (this), cle = a.identifier] (bool coche)
            {
                if (moi != nullptr)
                    moi->manager.setMidiInputDeviceEnabled (cle, coche);
            });
        midi.repaint();
        disposer();
    }

    void disposer()
    {
        const auto fr = [] (const char* t) { return juce::String::fromUTF8 (t); };
        fermer.setBounds (getWidth() - 41, 9, 30, 30);
        const auto deux = separes(); // entrée et sortie sur deux appareils : la colonne de droite se partage
        libelles = { { gauche, 62, fr ("Pilote audio") }, { droite, 62, fr (deux ? "Entrée et sortie" : "Interface audio") },
                     { gauche, 144, fr ("Canaux d'entrée") }, { droite, 144, fr ("Canaux de sortie") },
                     { gauche, 322, fr ("Fréquence") }, { gauche, 384, fr ("Tampon") }, { droite, 322, fr ("Appareils MIDI") } };
        pilote.setBounds (gauche, 86, colonne, 31);
        appareil.setBounds (droite, 86, deux ? 112 : colonne, 31);
        sortie.setVisible (deux);
        sortie.setBounds (droite + 119, 86, 112, 31);
        essai.setBounds (droite + colonne - 48, 61, 48, 22);
        entrees.setBounds (gauche, 168, colonne, 126);
        sorties.setBounds (droite, 168, colonne, 126);
        frequence.setBounds (gauche, 346, colonne, 31);
        tampon.setBounds (gauche, 408, colonne, 31);
        panneau.setBounds (gauche, 453, 112, 31);
        relance.setBounds (gauche + 119, 453, 112, 31);
        midi.setBounds (droite, 346, colonne, 138);
        repaint();
    }

    struct Libelle { int x, y; juce::String texte; };

    reglages::Allure allure;
    juce::AudioDeviceManager& manager;
    BoutonIcone fermer { icones::croix, "Fermer", false };
    juce::ComboBox pilote { "Pilote audio" }, appareil { "Interface audio" }, sortie { "Sortie audio" }, frequence { juce::String::fromUTF8 ("Fréquence") }, tampon { "Tampon" };
    juce::TextButton essai { "TEST" }, panneau { "Pilote..." }, relance { "Relancer" };
    reglages::Cadre entrees, sorties, midi;
    std::vector<Libelle> libelles;
    juce::String erreur, latence;
    juce::ComponentDragger deplacement;
    juce::MidiDeviceListConnection branchements = juce::MidiDeviceListConnection::make ([this] { relire(); });
};
