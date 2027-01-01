#pragma once
#include "Filtres.h"

// Liste commune des presets : sections repliables, recherche, filtres, favoris.
class Panneau : public juce::Component, private juce::ListBoxModel, private juce::Timer, private juce::Thread
{
public:
    std::function<void (const Preset&)> surChoix;
    std::function<void (int)> surLargeur;

    explicit Panneau (juce::PropertiesFile& p) : juce::Thread ("Rack presets"), reglages (p)
    {
        for (auto& cle : juce::StringArray::fromLines (reglages.getValue ("favoris")))
            favoris.insert (cle);
        ouvertes.addLines (reglages.getValue ("sections", "Favoris\nMes presets"));
        recherche.setTextToShowWhenEmpty ("Rechercher", couleurs::discret);
        recherche.setTitle ("Rechercher un preset");
        recherche.setIndents (32, 8);
        recherche.setFont (police (15.0f));
        recherche.onTextChange = [this] { filtrer(); };
        recherche.onEscapeKey = [this] { recherche.clear(); filtrer(); };
        boutonFiltres.onClick = [this] { ouvrirFiltres(); };
        liste.setModel (this);
        liste.setTitle ("Presets");
        poignee.surGlisse = [this] (int dx) { if (surLargeur) surLargeur (poignee.depart + (aDroite ? -dx : dx)); };
        for (auto* c : std::initializer_list<juce::Component*> { &recherche, &boutonFiltres, &liste, &poignee })
            addAndMakeVisible (c);
        filtrer();
    }

    ~Panneau() override
    {
        stopThread (5000);
        liste.setModel (nullptr);
    }

    void actualiser (const juce::StringArray& nomsPlugins)
    {
        // À chaque retour sur la fenêtre : dater quelques dossiers suffit, relire 3 000 fichiers ne sert que s'ils ont changé.
        if (plugins == nomsPlugins && inchanges (dossiers))
            return lireAnalyses(); // un preset a pu être réenregistré sur place
        plugins = nomsPlugins;
       #ifdef RACK_DOSSIER_PRESETS
        const juce::File racine (RACK_DOSSIER_PRESETS);
       #else
        const auto racine = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("Neural DSP");
       #endif
        tous = listerPresets (racine, plugins, dossiers);
        trier (tous.begin(), tous.end(), {});
        filtrer();
        lireAnalyses();
    }

    void appliquer (const Affichage& a)
    {
        aDroite = a.panneauADroite;
        compact = a.compact;
        recherche.setTextToShowWhenEmpty ("Rechercher", couleurs::discret);
        recherche.applyColourToAllText (couleurs::texte);
        liste.setRowHeight (compact ? 28 : 42);
        resized();
        repaint();
    }

    // Surligne le preset affiché par le plugin, sans le recharger, et le renvoie (nul s'il est inconnu).
    const Preset* surligner (juce::int64 uid)
    {
        if (! isTimerRunning()) // sinon l'utilisateur est déjà passé au suivant avec les flèches
        {
            affiche = uid;
            selectionner();
        }
        for (auto& p : tous)
            if (uid != 0 && p.uid == uid)
                return &p;
        return nullptr;
    }

    // Parcourt les presets retenus par la recherche et les filtres, sections repliées comprises.
    void avancer (int pas)
    {
        if (visibles.empty())
            return;
        const auto n = (int) visibles.size();
        const auto ici = std::find_if (visibles.begin(), visibles.end(), [this] (auto& p) { return p.uid == affiche; });
        const auto i = ici == visibles.end() ? (pas > 0 ? 0 : n - 1) : ((int) std::distance (visibles.begin(), ici) + pas + n) % n;
        choisir (visibles[(size_t) i]);
        selectionner();
    }

    // Preset rappelé par une pédale ; rien s'il n'existe plus.
    void choisirCle (const juce::String& cle)
    {
        const auto p = std::find_if (tous.begin(), tous.end(), [&] (auto& q) { return q.cle() == cle; });
        if (p == tous.end())
            return;
        choisir (*p);
        selectionner();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (couleurs::panneau);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        icones::dessiner (g, icones::loupe, recherche.getBounds().removeFromLeft (34).withSizeKeepingCentre (18, 18).toFloat(), couleurs::discret);
        if (visibles.empty() && ! tous.empty())
        {
            g.setColour (couleurs::discret);
            g.setFont (police (14.0f));
            g.drawFittedText (analyses.empty() ? "Lecture des presets..." : "Aucun preset ne correspond.", liste.getBounds().removeFromTop (60), juce::Justification::centred, 2);
        }
    }

    void resized() override
    {
        poignee.setBounds (aDroite ? 0 : getWidth() - 5, 0, 5, getHeight());
        auto zone = getLocalBounds().reduced (1, 0);
        auto haut = zone.removeFromTop (54).reduced (9, 10);
        boutonFiltres.setBounds (haut.removeFromRight (boutonFiltres.largeur()));
        haut.removeFromRight (8);
        recherche.setBounds (haut);
        if (const auto h = couler (actifs, zone.reduced (9, 0)); h > 0)
            zone.removeFromTop (h + 10);
        liste.setBounds (zone);
    }

private:
    static constexpr int largeurEtoile = 40;

    struct Ligne { int preset = -1, niveau = 0, nombre = 0; juce::String titre, section; };

    // Bord que l'on tire pour changer la largeur.
    struct Poignee : juce::Component
    {
        Poignee() { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
        void mouseDown (const juce::MouseEvent&) override { depart = getParentWidth(); }
        void mouseDrag (const juce::MouseEvent& e) override { surGlisse (e.getScreenX() - e.getMouseDownScreenX()); }
        std::function<void (int)> surGlisse;
        int depart = 0;
    };

    // Amplis et effets sont lus à part : ouvrir 3 000 fichiers bloquerait l'interface.
    // Seuls les fichiers nouveaux ou modifiés sont ouverts.
    void lireAnalyses()
    {
        aRelire = enLecture;
        if (enLecture || tous.empty())
            return; // reprend de lui-même à la fin de la lecture en cours
        aLire.clear();
        for (auto& p : tous)
        {
            const auto a = analyses.find (p.uid);
            aLire.emplace_back (p.fichier, a == analyses.end() ? -1 : a->second.date);
        }
        enLecture = startThread (juce::Thread::Priority::low);
    }

    void filtrer()
    {
        const auto cherche = recherche.getText();
        visibles.clear();
        for (auto& p : tous)
        {
            const auto a = analyses.find (p.uid);
            if (correspond (p, cherche) && filtres.accepte (p, a != analyses.end() ? &a->second : nullptr, favoris))
                visibles.push_back (p);
        }
        // « tous » est déjà trié : les favoris remontent, et eux seuls sont à trier.
        const auto suite = std::stable_partition (visibles.begin(), visibles.end(), [this] (auto& p) { return favoris.contains (p.cle()); });
        trier (visibles.begin(), suite, favoris);

        actifs.clear();
        const auto pastille = [this] (const juce::String& nom, std::function<void()> retirer)
        {
            auto& p = actifs.emplace_back (std::make_unique<Pastille> (nom, true));
            p->setTooltip ("Retirer ce filtre");
            // Différé : le clic détruit la pastille elle-même.
            p->onClick = [this, retirer] { juce::MessageManager::callAsync ([moi = SafePointer<Panneau> (this), retirer] { if (moi != nullptr) { retirer(); moi->filtrer(); } }); };
            addAndMakeVisible (*p);
        };
        for (auto* l : { &filtres.amplis, &filtres.effets })
            for (auto& nom : *l)
                pastille (nom, [l, nom] { l->removeString (nom); });
        for (auto& p : filtres.plugins)
            pastille (nomCourt (p), [this, p] { filtres.plugins.removeString (p); });
        if (filtres.artiste.isNotEmpty())
            pastille (filtres.artiste, [this] { filtres.artiste.clear(); });
        for (auto [nom, valeur] : { std::pair<const char*, bool*> { "Favoris", &filtres.favoris }, { "Mes presets", &filtres.miens }, { "Usine", &filtres.usine } })
            if (*valeur)
                pastille (nom, [v = valeur] { *v = false; });

        construireLignes();
        resized();
        repaint();
    }

    juce::String section (const Preset& p) const
    {
        return favoris.contains (p.cle()) ? "Favoris" : p.deLUtilisateur() ? "Mes presets" : nomCourt (p.plugin);
    }

    void construireLignes()
    {
        lignes.clear();
        const auto aPlat = recherche.getText().trim().isNotEmpty();
        size_t entete = 0, sousEntete = 0;
        for (size_t i = 0; i < visibles.size(); ++i)
        {
            const auto& p = visibles[i];
            auto cache = false;
            if (! aPlat)
            {
                const auto s = section (p);
                if (lignes.empty() || lignes[entete].section != s)
                {
                    entete = lignes.size();
                    sousEntete = 0;
                    lignes.push_back ({ -1, 0, 0, s, s });
                }
                ++lignes[entete].nombre;
                cache = ! ouverte (s);

                // Dans un plugin, un second niveau par artiste.
                if (const auto groupe = p.groupe(); ! cache && s == nomCourt (p.plugin) && groupe.isNotEmpty())
                {
                    const auto cle = s + "/" + groupe;
                    if (sousEntete == 0 || lignes[sousEntete].section != cle)
                    {
                        sousEntete = lignes.size();
                        lignes.push_back ({ -1, 1, 0, groupe, cle });
                    }
                    ++lignes[sousEntete].nombre;
                    cache = ! ouverte (cle);
                }
            }
            if (! cache)
                lignes.push_back ({ (int) i, 0, 0, {}, {} });
        }
        liste.updateContent();
        selectionner();
        liste.repaint();
    }

    // Avec un filtre, tout est déplié : le résultat doit se voir. Ce qu'on replie alors ne vaut que pour ce filtre.
    bool ouverte (const juce::String& cle) const { return filtres.actif() ? ! repliees.contains (cle) : ouvertes.contains (cle); }

    void basculer (const juce::String& cle)
    {
        auto& ensemble = filtres.actif() ? repliees : ouvertes;
        if (ensemble.contains (cle)) ensemble.removeString (cle); else ensemble.add (cle);
        reglages.setValue ("sections", ouvertes.joinIntoString ("\n"));
        construireLignes();
    }

    void selectionner()
    {
        liste.deselectAllRows();
        for (size_t i = 0; i < lignes.size() && affiche != 0; ++i)
            if (lignes[i].preset >= 0 && visibles[(size_t) lignes[i].preset].uid == affiche)
                liste.selectRow ((int) i);
        stopTimer(); // une sélection rétablie ne recharge pas le son
    }

    void ouvrirFiltres()
    {
        auto vue = std::make_unique<VueFiltres> (filtres, plugins,
            [this]
            {
                juce::StringArray noms;
                for (auto& p : tous)
                    if (filtres.plugins.isEmpty() || filtres.plugins.contains (p.plugin))
                        noms.addIfNotAlreadyThere (p.groupe());
                noms.removeEmptyStrings();
                noms.sortNatural();
                return noms;
            },
            [this] { repliees.clear(); filtrer(); });
        juce::CallOutBox::launchAsynchronously (std::move (vue), boutonFiltres.getScreenBounds(), nullptr);
    }

    void basculerFavori (const Preset& p)
    {
        const auto cle = p.cle();
        if (favoris.erase (cle) == 0)
            favoris.insert (cle);
        juce::StringArray lignesFavoris;
        for (auto& f : favoris)
            lignesFavoris.add (f);
        reglages.setValue ("favoris", lignesFavoris.joinIntoString ("\n"));
        filtrer();
    }

    void choisir (Preset p)
    {
        affiche = p.uid;
        if (surChoix)
            surChoix (p);
    }

    const Ligne* ligneA (int i) const { return juce::isPositiveAndBelow (i, (int) lignes.size()) ? &lignes[(size_t) i] : nullptr; }

    int getNumRows() override { return (int) lignes.size(); }

    juce::String getNameForRow (int i) override
    {
        const auto* l = ligneA (i);
        if (l == nullptr) return {};
        if (l->preset < 0) return l->titre + ", " + juce::String (l->nombre) + " presets, " + (ouverte (l->section) ? "ouvert" : juce::String::fromUTF8 ("replié"));
        const auto& p = visibles[(size_t) l->preset];
        return p.nom() + ", " + nomCourt (p.plugin) + (favoris.contains (p.cle()) ? ", favori" : "");
    }

    void paintListBoxItem (int i, juce::Graphics& g, int largeur, int h, bool choisi) override
    {
        const auto* l = ligneA (i);
        if (l == nullptr)
            return;
        const auto surligne = choisi && l->preset >= 0;
        if (choisi)
        {
            g.setColour (surligne ? couleurs::choisi : couleurs::champ);
            g.fillRoundedRectangle (juce::Rectangle<int> (largeur, h).toFloat().reduced (8.0f, 1.0f), 8.0f);
        }
        auto zone = juce::Rectangle<int> (largeur, h);

        if (l->preset < 0)
        {
            zone = zone.withTrimmedLeft (10 + 16 * l->niveau).withTrimmedRight (14);
            icones::dessiner (g, ouverte (l->section) ? icones::bas : icones::droite, zone.removeFromLeft (18).withSizeKeepingCentre (18, 18).toFloat(), couleurs::texte);
            g.setColour (couleurs::discret);
            g.setFont (police (13.0f));
            g.drawText (juce::String (l->nombre), zone.removeFromRight (44), juce::Justification::centredRight);
            g.setColour (couleurs::texte);
            g.setFont (police (15.0f, l->niveau == 0));
            g.drawText (l->titre, zone.withTrimmedLeft (8), juce::Justification::centredLeft);
            return;
        }

        const auto& p = visibles[(size_t) l->preset];
        const auto favori = favoris.contains (p.cle());
        icones::dessiner (g, icones::etoile, zone.removeFromRight (largeurEtoile).withSizeKeepingCentre (18, 18).toFloat(), favori ? (surligne ? couleurs::etoileChoisie : couleurs::accent) : surligne ? couleurs::surChoisi.withMultipliedAlpha (0.6f) : couleurs::eteint, favori);
        zone.removeFromLeft (26);
        const auto detail = nomCourt (p.plugin) + (p.groupe().isEmpty() ? "" : ", " + p.groupe());
        const auto fNom = police (15.0f), fDetail = police (13.0f);
        if (compact)
        {
            const auto place = juce::jmin (largeurTexte (fDetail, detail) + 8, zone.getWidth() - juce::jmin (zone.getWidth() - 60, largeurTexte (fNom, p.nom())));
            g.setColour (surligne ? couleurs::surChoisi.withMultipliedAlpha (0.75f) : couleurs::discret);
            g.setFont (fDetail);
            g.drawText (detail, zone.removeFromRight (juce::jmax (0, place)), juce::Justification::centredRight);
        }
        else
        {
            zone.reduce (0, 3);
            g.setColour (surligne ? couleurs::surChoisi.withMultipliedAlpha (0.75f) : couleurs::discret);
            g.setFont (fDetail);
            g.drawText (detail, zone.removeFromBottom (17), juce::Justification::centredLeft);
        }
        g.setColour (surligne ? couleurs::surChoisi : couleurs::texte);
        g.setFont (fNom);
        g.drawText (p.nom(), zone, juce::Justification::centredLeft);
    }

    void listBoxItemClicked (int i, const juce::MouseEvent& e) override
    {
        const auto* l = ligneA (i);
        if (l == nullptr)
            return;
        if (l->preset < 0)
            return basculer (juce::String (l->section));
        const auto p = visibles[(size_t) l->preset];
        if (e.getEventRelativeTo (&liste).x > liste.getVisibleRowWidth() - largeurEtoile)
            basculerFavori (p);
        else
            choisir (p);
    }

    void returnKeyPressed (int i) override
    {
        if (const auto* l = ligneA (i); l != nullptr && l->preset < 0)
        {
            basculer (juce::String (l->section));
            liste.selectRow (i);
            stopTimer();
        }
    }

    // Flèches haut/bas : le court délai évite de charger chaque preset survolé quand la touche reste enfoncée.
    void selectedRowsChanged (int) override
    {
        if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
            startTimer (200);
    }

    void timerCallback() override
    {
        stopTimer();
        if (const auto* l = ligneA (liste.getSelectedRow()); l != nullptr && l->preset >= 0)
            choisir (visibles[(size_t) l->preset]);
    }

    void run() override
    {
        std::map<juce::int64, Analyse> lues;
        for (auto& [f, date] : aLire)
        {
            if (threadShouldExit())
                return;
            if (auto a = analyserSiChange (f, date))
                lues[f.hashCode64()] = std::move (*a);
        }
        juce::MessageManager::callAsync ([moi = soi, resultat = std::move (lues)]() mutable
        {
            if (moi == nullptr)
                return;
            const auto change = ! resultat.empty();
            resultat.merge (moi->analyses); // les nouvelles remplacent les anciennes
            moi->analyses = std::move (resultat);
            if (change && moi->filtres.actif())
                moi->filtrer();
            moi->stopThread (1000); // il n'a plus rien à faire que finir
            moi->enLecture = false;
            if (moi->aRelire)
                moi->lireAnalyses(); // des presets ont pu arriver pendant la lecture
        });
    }

    juce::PropertiesFile& reglages;
    const SafePointer<Panneau> soi { this }; // créé ici : le premier d'un composant ne peut pas naître sur un autre fil
    juce::int64 affiche = 0; // preset affiché par le plugin ouvert
    juce::StringArray plugins, ouvertes, repliees;
    Favoris favoris;
    DatesDossiers dossiers;
    Filtres filtres;
    std::vector<Preset> tous, visibles;
    std::vector<Ligne> lignes;
    std::vector<std::pair<juce::File, juce::int64>> aLire; // et la date de la dernière lecture
    std::map<juce::int64, Analyse> analyses;
    std::vector<std::unique_ptr<Pastille>> actifs;
    juce::TextEditor recherche;
    BoutonIcone boutonFiltres { icones::filtre, "Filtres", true, true };
    juce::ListBox liste;
    Poignee poignee;
    bool aDroite = false, compact = false, enLecture = false, aRelire = false;
};
