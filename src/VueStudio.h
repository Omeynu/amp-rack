#pragma once
#include "Pedalier.h"
#include "Sessions.h"
#include "Style.h"

namespace icones
{
    inline constexpr auto lire = "M5 3.5v11l9-5.5z", arreter = "M4.5 4.5h9v9h-9z", plus = "M9 3v12M3 9h12", metronome = "M6.5 3h5L15 15.5H3zM9 12l4.5-7.5",
                          corbeille = "M4 5h10M7 5V3h4v2M5 5l1 10h6l1-10", annuler = "M6 4L3 7l3 3M3 7h7a4 4 0 0 1 0 8H7", couches = "M3 6l6-3 6 3-6 3zM3 9.5l6 3 6-3M3 13l6 3 6-3",
                          dossier = "M2 5h5l1.5 2H16v8H2z", rond = "M13.5 9a4.5 4.5 0 1 1-9 0a4.5 4.5 0 1 1 9 0";
}

// Bouton compact : icône ou lettre, avec un état allumé.
class BoutonStudio : public juce::Button
{
public:
    BoutonStudio (const juce::String& nom, const char* trace, const juce::String& texteCourt = {}) : juce::Button (nom), icone (trace), texte (texteCourt) { setTooltip (nom); }

    bool allumable = false; // l'icône prend la couleur d'accent quand le bouton est actif
    const char* icone;
    juce::String texte;
    bool fond = false;

    int largeur() const { return (icone != nullptr ? 18 : 0) + (texte.isNotEmpty() ? largeurTexte (police (15.0f, true), texte) + (icone != nullptr ? 8 : 0) : 0) + 20; }

    void paintButton (juce::Graphics& g, bool survol, bool) override
    {
        const auto actif = getToggleState();
        const auto lettre = icone == nullptr && fond;
        auto couleur = couleurs::texte;
        if (fond || survol)
        {
            g.setColour (lettre && actif ? couleurs::choisi : couleurs::champ);
            g.fillRoundedRectangle (getLocalBounds().toFloat(), juce::jmin (8.0f, (float) getHeight() * 0.22f));
        }
        if (lettre && actif) couleur = couleurs::surChoisi;
        else if (actif && allumable) couleur = couleurs::accent;
        couleur = couleur.withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f);
        auto zone = getLocalBounds();
        const auto plein = icone == icones::lire || icone == icones::arreter || icone == icones::rond;
        if (icone != nullptr)
            icones::dessiner (g, icone, (texte.isEmpty() ? zone : zone.removeFromLeft (28).withTrimmedLeft (10)).withSizeKeepingCentre (18, 18).toFloat(), icone == icones::rond ? couleurs::sature : couleur, plein);
        if (texte.isNotEmpty())
        {
            g.setColour (couleur);
            g.setFont (police (lettre ? 13.5f : 15.0f, true));
            g.drawText (texte, icone != nullptr ? zone.withTrimmedLeft (8) : zone, icone != nullptr ? juce::Justification::centredLeft : juce::Justification::centred);
        }
        if (hasKeyboardFocus (true))
        {
            g.setColour (couleurs::texte);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
        }
    }
};

struct Volume : juce::Slider
{
    Volume() : juce::Slider (LinearHorizontal, NoTextBox) { setRange (0, 1); setDoubleClickReturnValue (true, 0.8); setTitle ("Volume"); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre ((float) getWidth() - 14, 4);
        const auto x = r.getX() + r.getWidth() * (float) valueToProportionOfLength (getValue());
        g.setColour (couleurs::champ);
        g.fillRoundedRectangle (r, 2);
        g.setColour (couleurs::texte);
        g.fillRoundedRectangle (r.withRight (x), 2);
        g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ x, r.getCentreY() }));
        if (hasKeyboardFocus (true))
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
    }
};

class VueBoucle : public juce::Component
{
public:
    static constexpr int hauteur = 54;

    VueBoucle (Studio& s, Boucle& b, std::function<void()> modifiee, std::function<void (Boucle&)> supprimer, std::function<void (Boucle&)> exporter)
        : studio (s), boucle (b), surModif (std::move (modifiee)), surExport (std::move (exporter))
    {
        for (auto* c : std::initializer_list<juce::Component*> { &lecture, &nom, &muet, &solo, &vitesse, &volume, &couche, &annuler, &effacer })
            addAndMakeVisible (c);
        nom.setText (b.nom, juce::dontSendNotification);
        nom.setEditable (false, true);
        nom.setFont (police (15.0f));
        nom.setBorderSize ({ 0, 0, 0, 0 });
        nom.setTooltip ("Double-clic pour renommer");
        nom.onTextChange = [this] { if (nom.getText().trim().isEmpty()) nom.setText (boucle.nom, juce::dontSendNotification); boucle.nom = nom.getText().trim(); surModif(); };
        for (auto* c : { &muet, &solo, &vitesse })
            c->fond = true;
        couche.allumable = true;
        volume.setValue (b.volume, juce::dontSendNotification);
        volume.onValueChange = [this] { boucle.volume = (float) volume.getValue(); surModif(); };
        const auto basculer = [this] (std::atomic<bool>& v) { v = ! v; surModif(); rafraichir(); };
        lecture.onClick = [this, basculer] { basculer (boucle.lecture); };
        muet.onClick    = [this, basculer] { basculer (boucle.muet); };
        solo.onClick    = [this, basculer] { basculer (boucle.solo); };
        couche.onClick  = [this] { studio.superposer (boucle); surModif(); };
        annuler.onClick = [this] { studio.annulerCouche (boucle); surModif(); rafraichir(); };
        effacer.onClick = [this, supprimer] { supprimer (boucle); };
        vitesse.onClick = [this] { ouvrirVitesse(); };
        rafraichir();
    }

    Boucle& cible() const { return boucle; }

    // Appelée 25 fois par seconde : ne redessine que ce qui a bougé.
    void rafraichir()
    {
        const auto etat = boucle.etat.load();
        const Apparence neuve { etat, boucle.lecture, boucle.muet, boucle.solo, boucle.inverse, boucle.vitesse, boucle.longueur > 0, studio.joue(), studio.peutSuperposer (boucle), studio.peutAnnuler (boucle) };
        if (vue != neuve)
        {
            vue = neuve;
            lecture.icone = boucle.lecture ? icones::arreter : icones::lire;
            lecture.setTooltip (juce::String::fromUTF8 (boucle.lecture ? "Arrêter cette boucle" : "Lire cette boucle"));
            muet.setToggleState (boucle.muet, juce::dontSendNotification);
            solo.setToggleState (boucle.solo, juce::dontSendNotification);
            couche.setToggleState (etat == Boucle::superpose, juce::dontSendNotification);
            couche.setEnabled (etat == Boucle::superpose || studio.peutSuperposer (boucle));
            annuler.setEnabled (studio.peutAnnuler (boucle));
            vitesse.setEnabled (etat == Boucle::joue);
            vitesse.texte = juce::String::fromUTF8 (boucle.inverse ? "‹ " : "") + juce::String::fromUTF8 (boucle.vitesse == 0.5f ? "½x" : boucle.vitesse == 2.0f ? "2x" : "1x");
            vitesse.setToggleState (boucle.inverse || boucle.vitesse != 1.0f, juce::dontSendNotification);
            repaint();
        }

        // Relire toute la prise coûte : seulement si le son a changé, ou de temps en temps pendant qu'il s'enregistre.
        const auto enTrain = etat == Boucle::enregistre || etat == Boucle::finition || etat == Boucle::superpose;
        const std::pair contenu { boucle.longueur.load(), boucle.prises.size() };
        if (enTrain ? ++passage % 5 == 0 : contenu != ondeDe)
        {
            calculerOnde();
            ondeDe = enTrain ? std::pair<juce::int64, size_t> { -1, 0 } : contenu;
            repaint (zoneOnde);
        }

        if (const auto a = boucle.avancement.load(), l = (float) zoneOnde.getWidth(); (int) (a * l) != (int) (tete * l))
        {
            const auto x = zoneOnde.getX() + (int) (juce::jmin (a, tete) * l);
            repaint (x - 4, zoneOnde.getY(), (int) (std::abs (a - tete) * l) + 10, zoneOnde.getHeight());
            tete = a;
        }
    }

    void resized() override
    {
        auto zone = getLocalBounds().reduced (10, 0);
        const auto placer = [&] (juce::Component& c, int l, int h) { c.setBounds (zone.removeFromLeft (l).withSizeKeepingCentre (l, h)); };
        placer (lecture, 34, 34);
        zone.removeFromLeft (8);
        auto texte = zone.removeFromLeft (170);
        nom.setBounds (texte.withHeight (20).withY (8));
        zoneDetail = texte.withHeight (17).withY (28);
        auto droite = zone.removeFromRight (juce::jmin (356, zone.getWidth()));
        zoneOnde = zone.reduced (10, 7);
        std::swap (zone, droite);
        placer (muet, 28, 28);    zone.removeFromLeft (5);
        placer (solo, 28, 28);    zone.removeFromLeft (5);
        placer (vitesse, 46, 28); zone.removeFromLeft (8);
        placer (volume, 116, 28); zone.removeFromLeft (8);
        placer (couche, 34, 34);
        placer (annuler, 34, 34);
        placer (effacer, 34, 34);
        ondeDe = { -1, 0 };
        rafraichir();
    }

    void paint (juce::Graphics& g) override
    {
        const auto etat = boucle.etat.load();
        const auto audible = boucle.lecture && ! boucle.muet;
        g.setColour (couleurs::discret);
        g.setFont (police (13.0f));
        g.drawText (etat <= Boucle::attente ? juce::String ("Attend le bon moment...") : etat == Boucle::enregistre ? juce::String ("Enregistrement") : boucle.detail, zoneDetail, juce::Justification::centredLeft);

        const auto prend = etat == Boucle::enregistre || etat == Boucle::superpose;
        const auto couleur = (prend ? couleurs::accent : couleurs::texte).withMultipliedAlpha (audible ? 1.0f : 0.35f);
        for (size_t i = 0; i < onde.size(); ++i)
        {
            const auto h = juce::jmax (1.0f, onde[i] * (float) zoneOnde.getHeight());
            g.setColour (couleur.withMultipliedAlpha (etat == Boucle::enregistre || (float) i / (float) onde.size() < tete ? 1.0f : 0.5f));
            g.fillRect ((float) zoneOnde.getX() + (float) i * 3, (float) zoneOnde.getCentreY() - h / 2, 2.0f, h);
        }
        if (boucle.longueur > 0 && studio.joue())
        {
            g.setColour (couleurs::accent);
            g.fillRect ((float) zoneOnde.getX() + tete * (float) zoneOnde.getWidth(), (float) zoneOnde.getY(), 2.0f, (float) zoneOnde.getHeight());
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() || boucle.enPrise())
            return;
        juce::PopupMenu m;
        m.addItem ("Exporter en WAV...", [moi = SafePointer<VueBoucle> (this)] { if (moi != nullptr) moi->surExport (moi->boucle); });
        m.addItem ("Renommer", [moi = SafePointer<VueBoucle> (this)] { if (moi != nullptr) moi->nom.showEditor(); });
        m.showMenuAsync (juce::PopupMenu::Options());
    }

private:
    void ouvrirVitesse()
    {
        juce::PopupMenu m;
        for (auto [texte, valeur] : { std::pair { "Demi-vitesse", 0.5f }, std::pair { "Normale", 1.0f }, std::pair { "Double", 2.0f } })
            m.addItem (texte, true, juce::approximatelyEqual (boucle.vitesse.load(), valeur), [moi = SafePointer<VueBoucle> (this), choisie = valeur] { if (moi != nullptr) { moi->boucle.vitesse = choisie; moi->surModif(); moi->rafraichir(); } });
        m.addSeparator();
        m.addItem (juce::String::fromUTF8 ("À l'envers"), true, boucle.inverse, [moi = SafePointer<VueBoucle> (this)] { if (moi != nullptr) { moi->boucle.inverse = ! moi->boucle.inverse; moi->surModif(); moi->rafraichir(); } });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (vitesse));
    }

    void calculerOnde()
    {
        const auto n = zoneOnde.getWidth() / 3;
        onde.assign ((size_t) juce::jmax (0, n), 0.0f);
        const auto longueur = boucle.longueur > 0 ? boucle.longueur.load() : boucle.prises.empty() ? 0 : boucle.prises[0]->capacite();
        if (n <= 0 || longueur <= 0)
            return;
        float maximum = 0.05f;
        for (int i = 0; i < n; ++i)
        {
            const auto debut = longueur * i / n, fin = longueur * (i + 1) / n;
            const auto pas = juce::jmax<juce::int64> (1, (fin - debut) / 48);
            for (auto k = debut; k < fin; k += pas)
            {
                float v = 0;
                for (auto& p : boucle.prises)
                    if (k < p->capacite())
                        v += p->a (k)[0];
                onde[(size_t) i] = juce::jmax (onde[(size_t) i], std::abs (v));
            }
            maximum = juce::jmax (maximum, onde[(size_t) i]);
        }
        for (auto& v : onde)
            v /= maximum;
    }

    Studio& studio;
    Boucle& boucle;
    std::function<void()> surModif;
    std::function<void (Boucle&)> surExport;
    BoutonStudio lecture { "Lecture", icones::arreter }, muet { "Muet", nullptr, "M" }, solo { "Solo", nullptr, "S" }, vitesse { "Vitesse et sens", nullptr, "1x" },
                 couche { "Superposer une couche", icones::couches }, annuler { juce::String::fromUTF8 ("Annuler la dernière couche"), icones::annuler }, effacer { "Supprimer la boucle", icones::corbeille };
    juce::Label nom;
    Volume volume;
    juce::Rectangle<int> zoneDetail, zoneOnde;
    std::vector<float> onde;
    std::pair<juce::int64, size_t> ondeDe { -1, 0 }; // longueur et nombre de prises de l'onde affichée
    float tete = 0;                                  // position affichée
    using Apparence = std::tuple<int, bool, bool, bool, bool, float, bool, bool, bool, bool>;
    std::optional<Apparence> vue;
    int passage = 0;
};

// Un rond par temps ; un clic passe de fort à faible, puis muet.
class RondsTemps : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RondsTemps (Studio::Metronome& m) : metronome (m) { setTooltip ("Clic sur un temps : fort, faible ou muet"); }

    void paint (juce::Graphics& g) override
    {
        const auto n = metronome.temps.load(), courant = metronome.tempsAffiche.load();
        for (int t = 0; t < n; ++t)
        {
            const auto c = centre (t);
            const auto etat = metronome.etats[(size_t) t].load();
            const auto d = juce::jmin (pas() * 0.62f, etat == Studio::fort ? 18.0f : 11.0f);
            const auto rond = juce::Rectangle<float> (d, d).withCentre (c);
            g.setColour (t == courant ? couleurs::accent : etat == Studio::fort ? couleurs::texte : couleurs::eteint);
            if (etat == Studio::silence) g.drawEllipse (rond, 1.2f); else g.fillEllipse (rond);
            if (metronome.debutDeGroupe (t) && (t == 0 || metronome.division == 8))
                g.fillEllipse (juce::Rectangle<float> (4, 4).withCentre (c.translated (0, t == 0 ? -16.0f : 16.0f)));
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto t = (int) ((float) e.x / pas());
        if (! juce::isPositiveAndBelow (t, metronome.temps.load()))
            return;
        auto& etat = metronome.etats[(size_t) t];
        etat = (etat + 2) % 3;
        repaint();
    }

private:
    float pas() const { return (float) getWidth() / (float) metronome.temps.load(); }
    juce::Point<float> centre (int t) const { return { pas() * ((float) t + 0.5f), (float) getHeight() / 2 }; }
    Studio::Metronome& metronome;
};

// Bulle du métronome, avec les réglages de celui des Archetypes.
class VueMetronome : public juce::Component, private juce::Timer
{
public:
    VueMetronome (Studio::Metronome& m, std::function<void (int)> surMesure) : metronome (m), ronds (m)
    {
        for (int i = 0; i < (int) Studio::mesures().size(); ++i)
            mesure.addItem (Studio::nomMesure (i), i + 1);
        mesure.setSelectedId (m.mesure + 1, juce::dontSendNotification);
        mesure.onChange = [this, surMesure] { surMesure (mesure.getSelectedId() - 1); remplirRythme(); repaint(); };
        int i = 0;
        for (auto* n : { "Bip", "Bloc et shaker", "Cloche", "Numérique", "Batterie", "Batterie douce" })
            son.addItem (juce::String::fromUTF8 (n), ++i);
        son.setSelectedId (m.son + 1, juce::dontSendNotification);
        son.onChange = [this] { metronome.son = son.getSelectedId() - 1; };
        rythme.onChange = [this] { metronome.subdivision = rythme.getSelectedId(); };
        remplirRythme();
        volume.setValue (m.volume, juce::dontSendNotification);
        volume.setDoubleClickReturnValue (true, 0.6);
        volume.onValueChange = [this] { metronome.volume = (float) volume.getValue(); };
        pan.setRange (-50, 50, 1);
        pan.setDoubleClickReturnValue (true, 0);
        pan.setTitle ("Panoramique");
        pan.setValue (m.pan * 50.0f, juce::dontSendNotification);
        pan.onValueChange = [this] { metronome.pan = (float) pan.getValue() / 50.0f; repaint(); };
        decompte.setClickingTogglesState (true);
        decompte.setToggleState (m.decompte, juce::dontSendNotification);
        decompte.onClick = [this] { metronome.decompte = decompte.getToggleState(); };
        for (auto* c : std::initializer_list<juce::Component*> { &mesure, &son, &rythme, &volume, &pan, &ronds, &decompte })
            addAndMakeVisible (c);
        setSize (380, 262);
        mesure.setBounds (14, 32, 170, 32);
        son.setBounds (196, 32, 170, 32);
        rythme.setBounds (14, 92, 170, 32);
        volume.setBounds (190, 92, 90, 32);
        pan.setBounds (284, 92, 86, 32);
        ronds.setBounds (14, 140, 352, 52);
        decompte.setBounds (14, 210, 352, 32);
        startTimerHz (25);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (couleurs::texte);
        g.setFont (police (14.0f));
        const auto p = juce::roundToInt (pan.getValue());
        for (auto& [x, y, t] : { std::tuple { 16, 10, juce::String ("Mesure") }, std::tuple { 198, 10, juce::String ("Son") }, std::tuple { 16, 70, juce::String ("Rythme") }, std::tuple { 198, 70, juce::String ("Volume") },
                                 std::tuple { 291, 70, p == 0 ? juce::String ("Centre") : juce::String (std::abs (p)) + (p < 0 ? " gauche" : " droite") } })
            g.drawText (t, x, y, 100, 20, juce::Justification::centredLeft);
        g.setColour (couleurs::bord);
        g.fillRect (14, 200, 352, 1);
    }

private:
    void timerCallback() override
    {
        if (const auto t = metronome.tempsAffiche.load(); std::exchange (tempsVu, t) != t)
            ronds.repaint();
    }

    // Le rang choisi est gardé quand on passe de /4 à /8.
    void remplirRythme()
    {
        const auto huit = metronome.division == 8;
        rythme.clear (juce::dontSendNotification);
        int i = 0;
        for (auto* n : huit ? std::array { "1/8", "1/16", "1/16 triolet", "1/32" } : std::array { "1/4", "1/8", "1/8 triolet", "1/16" })
            rythme.addItem (n, ++i);
        rythme.setSelectedId (metronome.subdivision, juce::dontSendNotification);
    }

    Studio::Metronome& metronome;
    juce::ComboBox mesure { "Mesure" }, son { "Son" }, rythme { "Rythme" };
    Volume volume, pan;
    RondsTemps ronds;
    int tempsVu = -1;
    Pastille decompte { juce::String::fromUTF8 ("Une mesure de décompte avant la première boucle") };
};

class VueStudio : public juce::Component, private juce::Timer
{
public:
    static constexpr int hauteurBarre = 52, maxVisibles = 4;

    std::function<void()> surHauteur, surModif, surEnregistrer, surSession, surDossier;
    std::function<void (Boucle&)> surExport;
    std::function<juce::String()> detailCourant;

    explicit VueStudio (Studio& s) : studio (s)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &metronome, &tap, &bpm, &mesure, &reglage, &enregistrer, &dossier, &lecture, &nouvelle, &session, &vue })
            addAndMakeVisible (c);
        for (auto* b : { &tap, &mesure, &enregistrer, &lecture, &nouvelle, &session })
            b->fond = true;
        metronome.allumable = true;
        vue.setViewedComponent (&lignes, false);
        vue.setScrollBarsShown (true, false);
        vue.setScrollBarThickness (8);

        bpm.setEditable (true);
        bpm.setJustificationType (juce::Justification::centred);
        bpm.setFont (police (15.0f, true));
        bpm.setTitle ("Tempo en battements par minute");
        bpm.setTooltip ("Clic pour saisir, molette pour ajuster");
        bpm.onTextChange = [this] { if (const auto v = bpm.getText().replaceCharacter (',', '.').getDoubleValue(); v > 0) tempo (v); afficherTempo(); };
        metronome.onClick   = [this] { basculerMetronome(); };
        tap.onClick         = [this] { taper(); };
        mesure.onClick      = [this] { choisirMesure(); };
        reglage.onClick     = [this] { juce::CallOutBox::launchAsynchronously (std::make_unique<VueMetronome> (studio.metronome, [this] (int i) { poserMesure (i); }), reglage.getScreenBounds(), nullptr); };
        enregistrer.onClick = [this] { if (surEnregistrer) surEnregistrer(); };
        dossier.onClick     = [this] { if (surDossier) surDossier(); };
        lecture.onClick     = [this] { studio.lireOuArreter(); };
        nouvelle.onClick    = [this] { boucler(); };
        session.onClick     = [this] { if (surSession) surSession(); };
        afficherTempo();
        nommerSession ({}, false);
        startTimerHz (25);
    }

    int hauteur() const { return hauteurBarre + juce::jmin (maxVisibles, (int) vues.size()) * VueBoucle::hauteur; }

    void boucler()
    {
        if (studio.enCours() != nullptr)
        {
            studio.terminer();
            return modifier(); // la session a pu être enregistrée depuis le début de la prise
        }
        if (auto* b = studio.nouvelle ("Boucle " + juce::String (++numero), detailCourant ? detailCourant() : juce::String()); b != nullptr)
            modifier();
        synchroniser();
    }

    void superposerDerniere()
    {
        for (auto i = studio.liste().rbegin(); i != studio.liste().rend(); ++i)
            if ((*i)->etat == Boucle::superpose || studio.peutSuperposer (**i))
            {
                studio.superposer (**i);
                return modifier();
            }
    }

    void annulerDerniere()
    {
        for (auto i = studio.liste().rbegin(); i != studio.liste().rend(); ++i)
            if (studio.peutAnnuler (**i))
            {
                studio.annulerCouche (**i);
                return modifier();
            }
    }

    void basculerMetronome() { studio.metronome.actif = ! studio.metronome.actif; }

    void taper()
    {
        const auto t = juce::Time::getMillisecondCounterHiRes();
        if (! frappes.empty() && t - frappes.back() > 2000)
            frappes.clear();
        frappes.push_back (t);
        if (frappes.size() > 5)
            frappes.erase (frappes.begin());
        if (frappes.size() > 1)
            tempo (60000.0 * (double) (frappes.size() - 1) / (frappes.back() - frappes.front()));
        afficherTempo();
    }

    void nommerSession (const juce::String& nom, bool modifiee)
    {
        session.texte = (nom.isEmpty() ? juce::String ("Nouvelle session") : nom) + (modifiee ? " *" : "");
        resized();
        session.repaint();
    }

    void vider() { vues.clear(); }
    juce::Rectangle<int> zoneSession() const { return session.getBounds(); }

    void actualiserTout()
    {
        vues.clear();
        numero = (int) studio.liste().size();
        afficherTempo();
        synchroniser();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (couleurs::barre);
        const auto courant = studio.metronome.tempsAffiche.load();
        const auto n = studio.metronome.temps.load();
        for (int i = 0; i < n; ++i)
        {
            g.setColour (i == courant ? couleurs::accent : couleurs::eteint.withMultipliedAlpha (0.6f));
            g.fillEllipse ((float) zoneTemps.getX() + (float) i * 11, (float) zoneTemps.getCentreY() - 3.5f, 7, 7);
        }
        g.setColour (couleurs::champ);
        g.fillRoundedRectangle (bpm.getBounds().withWidth (bpm.getWidth() + 42).toFloat(), 8);
        g.setColour (couleurs::discret);
        g.setFont (police (13.5f));
        g.drawText ("BPM", bpm.getRight(), bpm.getY(), 36, bpm.getHeight(), juce::Justification::centredLeft);
        g.drawText (duree, zoneDuree, juce::Justification::centredLeft);
        g.setColour (couleurs::champ);
        for (auto x : separateurs)
            g.fillRect (x, 12, 1, hauteurBarre - 24);
    }

    void resized() override
    {
        auto zone = getLocalBounds();
        auto barre = zone.removeFromTop (hauteurBarre).reduced (10, 9);
        separateurs.clear();
        const auto placer = [&] (juce::Component& c, int l) { c.setBounds (barre.removeFromLeft (l)); barre.removeFromLeft (7); };
        const auto separer = [&] { barre.removeFromLeft (6); separateurs.push_back (barre.getX()); barre.removeFromLeft (13); };

        // Barre étroite : les libellés longs laissent la place aux icônes.
        const auto etroit = getWidth() < 1180;
        enregistrer.texte = etroit ? "" : studio.enregistrementEnCours() ? juce::String::fromUTF8 ("Arrêter") : "Enregistrer";
        lecture.texte = etroit ? "" : studio.joue() ? juce::String::fromUTF8 ("Tout arrêter") : "Tout lire";
        nouvelle.texte = etroit ? "" : studio.enCours() != nullptr ? "Finir la boucle" : "Nouvelle boucle";

        session.setBounds (barre.removeFromRight (juce::jmin (etroit ? 130 : 220, session.largeur())));
        barre.removeFromRight (10);
        placer (metronome, 34);
        placer (tap, 48);
        bpm.setBounds (barre.removeFromLeft (52));
        barre.removeFromLeft (49);
        placer (mesure, 48);
        zoneTemps = barre.removeFromLeft (11 * studio.metronome.temps.load());
        barre.removeFromLeft (4);
        placer (reglage, 34);
        separer();
        placer (enregistrer, enregistrer.largeur());
        zoneDuree = barre.removeFromLeft (46);
        placer (dossier, 34);
        separer();
        placer (lecture, lecture.largeur());
        placer (nouvelle, nouvelle.largeur());

        vue.setBounds (zone);
        const auto l = zone.getWidth() - ((int) vues.size() > maxVisibles ? 8 : 0);
        lignes.setSize (l, (int) vues.size() * VueBoucle::hauteur);
        for (size_t i = 0; i < vues.size(); ++i)
            vues[i]->setBounds (0, (int) i * VueBoucle::hauteur, l, VueBoucle::hauteur);
    }

private:
    void modifier() { if (surModif) surModif(); }

    void tempo (double v) { studio.changerTempo (std::round (v * 10) / 10); modifier(); }

    void afficherTempo() { bpm.setText (juce::String (studio.metronome.bpm.load(), 1).replaceCharacter ('.', ','), juce::dontSendNotification); }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& m) override
    {
        if (! bpm.getBounds().expanded (0, 6).withTrimmedRight (-42).contains (e.getEventRelativeTo (this).getPosition()))
            return juce::Component::mouseWheelMove (e, m);
        tempo (studio.metronome.bpm + (m.deltaY > 0 ? 1 : -1));
        afficherTempo();
    }

    void poserMesure (int i)
    {
        studio.metronome.choisirMesure (i);
        studio.changerTempo (studio.metronome.bpm);
        modifier();
        resized();
        repaint();
    }

    void choisirMesure()
    {
        juce::PopupMenu m;
        for (int i = 0; i < (int) Studio::mesures().size(); ++i)
        {
            if (i == 12) m.addColumnBreak();
            m.addItem (Studio::nomMesure (i), true, studio.metronome.mesure == i, [moi = SafePointer<VueStudio> (this), i] { if (moi != nullptr) moi->poserMesure (i); });
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (mesure));
    }

    // Aligne les lignes affichées sur les boucles du moteur.
    void synchroniser()
    {
        const auto& boucles = studio.liste();
        auto pareil = boucles.size() == vues.size();
        for (size_t i = 0; pareil && i < vues.size(); ++i)
            pareil = &vues[i]->cible() == boucles[i].get();
        if (pareil)
            return;
        vues.clear();
        for (auto& b : boucles)
        {
            vues.push_back (std::make_unique<VueBoucle> (studio, *b, [this] { modifier(); }, [this] (Boucle& c) { demanderSuppression (c); }, [this] (Boucle& c) { if (surExport) surExport (c); }));
            lignes.addAndMakeVisible (*vues.back());
        }
        resized();
        if (surHauteur) surHauteur();
        vue.setViewPosition (0, lignes.getHeight());
    }

    void retirer (Boucle& b)
    {
        // La vue d'abord : elle garde une référence sur la boucle.
        const auto v = std::find_if (vues.begin(), vues.end(), [&] (auto& p) { return &p->cible() == &b; });
        if (v != vues.end())
            vues.erase (v);
        studio.supprimer (b);
        resized();
        if (surHauteur) surHauteur();
        modifier();
    }

    void demanderSuppression (Boucle& b)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle (juce::String::fromUTF8 ("Supprimer « ") + b.nom + juce::String::fromUTF8 (" » ?"))
                                          .withMessage (juce::String::fromUTF8 ("Cette boucle et ses couches seront perdues."))
                                          .withButton ("Supprimer", 1).withButton ("Annuler", 0).withAssociatedComponent (this),
                                      [moi = SafePointer<VueStudio> (this), cible = &b] (int choix)
                                      {
                                          if (choix != 1 || moi == nullptr)
                                              return;
                                          for (auto& p : moi->studio.liste())
                                              if (p.get() == cible)
                                                  return moi->retirer (*p);
                                      });
    }

    void timerCallback() override
    {
        studio.entretenir();
        for (auto& b : studio.liste())
            if (b->etat == Boucle::joue && b->longueur == 0)
            {
                retirer (*b);
                break;
            }
        synchroniser();

        // Cachée ou réduite, la rangée ne sert plus qu'à entretenir la prise en cours, qui a quatre secondes d'avance.
        if (const auto periode = isShowing() ? 40 : 500; periode != getTimerInterval())
            startTimer (periode);
        if (! isShowing())
            return;
        for (auto& v : vues)
            v->rafraichir();

        if (studio.enregistrementEnCours())
        {
            if (debutPrise == 0) debutPrise = juce::Time::getMillisecondCounter();
            const auto s = (int) ((juce::Time::getMillisecondCounter() - debutPrise) / 1000);
            duree = juce::String (s / 60).paddedLeft ('0', 2) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
        }
        else
            debutPrise = 0;

        if (const auto t = studio.metronome.tempsAffiche.load(); std::exchange (tempsVu, t) != t)
            repaint (zoneTemps);

        const Apparence neuve { studio.joue(), studio.enCours() != nullptr, studio.enregistrementEnCours(), studio.metronome.actif, studio.liste().empty(), studio.metronome.temps, studio.metronome.division, duree };
        if (neuve == etatVu)
            return;
        etatVu = neuve;
        metronome.setToggleState (studio.metronome.actif, juce::dontSendNotification);
        mesure.texte = juce::String (studio.metronome.temps.load()) + "/" + juce::String (studio.metronome.division.load());
        lecture.icone = studio.joue() ? icones::arreter : icones::lire;
        lecture.setEnabled (! studio.liste().empty() && studio.enCours() == nullptr);
        nouvelle.icone = studio.enCours() != nullptr ? icones::arreter : icones::plus;
        enregistrer.icone = studio.enregistrementEnCours() ? icones::arreter : icones::rond;
        resized();
        repaint (0, 0, getWidth(), hauteurBarre);
    }

    void visibilityChanged() override { startTimer (40); }

    Studio& studio;
    BoutonStudio metronome { juce::String::fromUTF8 ("Métronome (M)"), icones::metronome }, tap { "Tap tempo (T)", nullptr, "TAP" }, mesure { "Mesure", nullptr, "4/4" },
                 reglage { juce::String::fromUTF8 ("Réglages du métronome"), icones::audio }, enregistrer { "Enregistrer (R)", icones::rond, "Enregistrer" },
                 dossier { "Ouvrir le dossier des enregistrements", icones::dossier }, lecture { juce::String::fromUTF8 ("Lire ou arrêter toutes les boucles (S)"), icones::lire, "Tout lire" },
                 nouvelle { "Commencer ou finir une boucle (Espace)", icones::plus, "Nouvelle boucle" }, session { "Session", icones::bas, "Nouvelle session" };
    juce::Label bpm;
    juce::Viewport vue;
    juce::Component lignes;
    std::vector<std::unique_ptr<VueBoucle>> vues;
    std::vector<double> frappes;
    std::vector<int> separateurs;
    juce::Rectangle<int> zoneTemps, zoneDuree;
    juce::String duree { "00:00" };
    using Apparence = std::tuple<bool, bool, bool, bool, bool, int, int, juce::String>;
    std::optional<Apparence> etatVu;
    int tempsVu = -1;
    juce::uint32 debutPrise = 0;
    int numero = 0;
};
