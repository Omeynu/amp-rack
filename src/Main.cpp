#include <juce_audio_utils/juce_audio_utils.h>
#include "Audio.h"
#include "Cadrage.h"
#include "Commandes.h"
#include "Icones.h"
#include "Onglets.h"
#include "Panneau.h"
#include "Reglages.h"
#include "VueAccordeur.h"
#include "VueStudio.h"

using namespace juce;

class Rack : public Component, private ChangeListener, private AudioProcessorListener, private Timer
{
public:
    explicit Rack (PropertiesFile& fichierReglages) : reglages (fichierReglages)
    {
        affichage.lire (reglages);
        addAndMakeVisible (message);
        message.setJustificationType (Justification::centred);
        message.setColour (Label::textColourId, couleurs::texte);

        for (auto* c : std::initializer_list<Component*> { &onglets, &commandes, &panneau, &vueStudio })
            addAndMakeVisible (c);
        addChildComponent (accordeur);
        accordeur.surFermer = [this] { accorder (false); };
        onglets.surChoix = [this] (const String& cle) { if (auto* p = trouver (cle)) choisir (*p); };
        panneau.surChoix = [this] (const Preset& p) { demander (p); };
        panneau.surLargeur = [this] (int l) { affichage.largeurPanneau = jlimit (240, 480, l); disposer(); };
        commandes.presets.onClick   = [this] { affichage.panneau = ! affichage.panneau; disposer(); };
        commandes.precedent.onClick = [this] { panneau.avancer (-1); };
        commandes.suivant.onClick   = [this] { panneau.avancer (1); };
        commandes.son.onClick       = [this] { couper (! muet); };
        commandes.audio.onClick     = [this] { ouvrirReglagesAudio(); };
        commandes.affichage.onClick = [this] { ouvrirAffichage(); };
        commandes.studio.onClick    = [this] { affichage.studio = ! affichage.studio; disposer(); };
        commandes.accordeur.onClick = [this] { agir (Pedalier::accordeur); };
        commandes.pleinEcran.onClick = [this] { if (surPleinEcran) surPleinEcran(); };

        formats.addFormat (std::make_unique<VST3PluginFormat>());
        if (auto xml = reglages.getXmlValue ("plugins"))
            connus.recreateFromXml (*xml);

        // Une guitare = une entrée ; l'utilisateur peut en activer une seconde dans les réglages.
        const auto sauvegarde = reglages.getXmlValue ("audio");
        const auto initiale = sauvegarde == nullptr ? configInitiale() : AudioDeviceManager::AudioDeviceSetup();
        const auto erreur = audioManager.initialise (1, 2, sauvegarde.get(), true, {}, sauvegarde == nullptr ? &initiale : nullptr);
        audioManager.addAudioCallback (&sortieAudio);
        audioManager.addMidiInputDeviceCallback ({}, &lecteur);
        audioManager.addMidiInputDeviceCallback ({}, &pedalier);
        brancherStudio();
        audioManager.addChangeListener (this);
        couper (reglages.getBoolValue ("muet", true)); // premier lancement muet : évite un larsen micro/enceintes

        if (erreur.isNotEmpty())
            alerte ("Audio indisponible", erreur);

        tailleLibre = reglages.getBoolValue ("tailleLibre");
        appliquerStyle();
        disposer();
        if (tailleLibre)
        {
            changerTaille (reglages.getIntValue ("largeur", getWidth()), reglages.getIntValue ("hauteur", getHeight()));
            hauteurVoulue = hauteurVisible();
        }
        actualiser();

        veille.startTimer (500);
    }

    // Appelée au démarrage et à chaque retour sur la fenêtre : prend les plugins et presets ajoutés entre-temps.
    void actualiser()
    {
        if (recherche != nullptr || occupe)
            return;

        StringArray fichiers, signatures;
        for (auto& chemin : vst3().searchPathsForPlugins (vst3().getDefaultLocationsToSearch(), true, false))
            if (estCandidat (chemin))
            {
                const File f (chemin);
                fichiers.add (chemin);
                signatures.add (chemin + String (f.getLastModificationTime().toMilliseconds()) + "/" + String (f.getSize()));
            }

        if (signatures == derniereRecherche)
            return actualiserPresets();

        derniereRecherche = signatures;
        for (auto& d : connus.getTypes())
            if (! fichiers.contains (d.fileOrIdentifier))
                connus.removeType (d);

        // Le fichier témoin met en liste noire un plugin qui a fait planter la recherche précédente.
        recherche = std::make_unique<PluginDirectoryScanner> (connus, vst3(), FileSearchPath(), false,
                                                              dossier().getChildFile ("recherche-en-cours.txt"));
        recherche->setFilesOrIdentifiersToScan (fichiers);
        startTimer (20);
    }

    ~Rack() override
    {
        stopTimer();
        veille.stopTimer();
        garderReprise();
        if (studio.joue())
        {
            studio.lireOuArreter(); // le temps du fondu, sinon les boucles se coupent net
            Thread::sleep (30);
        }
        audioManager.removeChangeListener (this);
        quitterCourant();
        audioManager.removeMidiInputDeviceCallback ({}, &pedalier);
        audioManager.removeMidiInputDeviceCallback ({}, &lecteur);
        studio.arreterEnregistrement();
        audioManager.removeAudioCallback (&sortieAudio);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (couleurs::fond);
        if (affichage.style == couleurs::plugin && fondPlugin.isValid())
        {
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.drawImage (fondPlugin, getLocalBounds().toFloat(), RectanglePlacement::stretchToFit);
        }
        else
        {
            const auto zone = zonePlugin().toFloat();
            const auto centre = zone.getCentre().translated (0, -zone.getHeight() * 0.15f);
            g.setGradientFill (ColourGradient (couleurs::halo, centre, couleurs::fond, centre.translated (jmax (zone.getWidth(), zone.getHeight()) * 0.7f, 0), true));
            g.fillRect (zone);
        }
        if (editeur != nullptr && editeur->isVisible())
            DropShadow (Colours::black.withAlpha (0.55f), 36, { 0, 12 }).drawForRectangle (g, editeur->getBounds());
    }

    void resized() override
    {
        auto zone = getLocalBounds();
        onglets.setBounds (affichage.colonne ? zone.removeFromLeft (onglets.epaisseur()) : zone.removeFromTop (onglets.epaisseur()));
        vueStudio.setVisible (affichage.studio);
        if (affichage.studio)
            vueStudio.setBounds (zone.removeFromBottom (jmin (vueStudio.hauteur(), jmax (VueStudio::hauteurBarre, zone.getHeight() - Commandes::hauteur - cadrage().plancher))));
        commandes.setBounds (affichage.commandesEnBas ? zone.removeFromBottom (Commandes::hauteur) : zone.removeFromTop (Commandes::hauteur));
        panneau.setVisible (affichage.panneau);
        if (affichage.panneau)
            panneau.setBounds (affichage.panneauADroite ? zone.removeFromRight (affichage.largeurPanneau) : zone.removeFromLeft (affichage.largeurPanneau));
        message.setBounds (zone.reduced (40));
        accordeur.setBounds (zone);
        jassert (zone == zonePlugin());
        if (editeur != nullptr)
            mene ? centrerEditeur (zone) : placerEditeur (zone);
        etaitAgrandie = etaitAgrandie || agrandie();
    }

    // Une taille que Rack n'a pas demandée vient de l'utilisateur : dès lors, c'est le plugin qui s'adapte.
    void tailleChangeeParFenetre()
    {
        if (changementInterne || agrandie())
            return;
        // Retour d'une fenêtre agrandie : le plugin a pu changer entre-temps.
        if (std::exchange (etaitAgrandie, false))
            return Timer::callAfterDelay (1, [moi = SafePointer<Rack> (this)] { if (moi != nullptr) moi->ajuster(); });
        if (getLocalBounds() == Rectangle<int> (derniereTaille.x, derniereTaille.y))
            return;
        if (! tailleLibre)
        {
            tailleLibre = true;
            reglages.setValue ("tailleLibre", true);
            resized();
        }
        hauteurVoulue = hauteurVisible();
    }

    void enregistrerTaille()
    {
        reglages.setValue ("largeur", getWidth());
        reglages.setValue ("hauteur", getHeight());
    }

    void childBoundsChanged (Component* enfant) override
    {
        if (enfant != editeur.get() || placement)
            return;

        // Le plugin a changé de taille de lui-même (sa poignée ou son menu).
        if (! adapter())
        {
            tailleNaturelle = courant->tailleNaturelle = { editeur->getWidth(), editeur->getHeight() };
            return ajuster();
        }
        const auto demandeRecente = Time::getMillisecondCounter() - derniereDemande < 1000; // réponse tardive à notre demande
        if (! demandeRecente)
        {
            const auto autour = habillage() + Point<int> (editeur->getWidth(), editeur->getHeight());
            if (! agrandie())
                hauteurVoulue = editeur->getHeight();
            if (const auto ecart = cadrage().epouser (hauteurVoulue) - autour; ! agrandie() && std::abs (ecart.x) <= 2 && std::abs (ecart.y) <= 2)
            {
                const ScopedValueSetter<bool> suivre (mene, true); // la fenêtre suit sa poignée
                changerTaille (autour.x, autour.y);
            }
            else // il ne tient pas ou ne remplit plus sa place : on le recadre une fois la poignée lâchée
                Timer::callAfterDelay (400, [moi = SafePointer<Rack> (this), numero = ++recadrage] { if (moi != nullptr && moi->recadrage == numero) moi->ajuster(); });
        }
        centrerEditeur (zonePlugin());
    }

    // Les plugins ne descendent pas tous sous 640 x 391 : en deçà, ils seraient coupés ou couvriraient la liste.
    // La barre de commandes demande, elle, 910 de large.
    Point<int> tailleMinimale() const { return { jmax (affichage.studio ? 980 : 910, habillage().x + 640), jmax (habillage().y - (affichage.studio ? vueStudio.hauteur() - VueStudio::hauteurBarre : 0) + 400, affichage.colonne ? (int) places.size() * 56 : 0) }; }

    std::function<void()> surPleinEcran, surMinimum;

private:
    struct Place
    {
        PluginDescription description;
        std::unique_ptr<AudioPluginInstance> instance;
        Point<int> tailleNaturelle; // choisie par le plugin ou dans son interface, jamais celle imposée par Rack
        String nomFichier() const { return File::createFileWithoutCheckingPath (description.fileOrIdentifier).getFileNameWithoutExtension(); }
    };

    static constexpr int largeurPlugin = 970, hauteurPlugin = 741; // Archetype à 100 %, avant toute ouverture

    void timerCallback() override
    {
        stopTimer(); // un plugin peut ouvrir une boîte de dialogue pendant son chargement
        message.setText ("Recherche des plugins : " + recherche->getNextPluginFileThatWillBeScanned(), dontSendNotification);
        String nom;
        if (recherche->scanNextFile (true, nom))
            return startTimer (20);

        const auto echecs = recherche->getFailedFiles();
        recherche.reset();
        if (auto xml = connus.createXml())
            reglages.setValue ("plugins", xml.get());
        ajouterPlaces();
        actualiserPresets();
        signalerEchecs (echecs);
    }

    void signalerEchecs (const StringArray& echecs)
    {
        const auto& bloques = connus.getBlacklistedFiles();
        if (! echecs.isEmpty())
            alerte (String::fromUTF8 ("Plugins non chargés"), echecs.joinIntoString ("\n"));
        if (! bloques.isEmpty())
            AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                        .withTitle (String::fromUTF8 ("Plugins mis de côté"))
                                        .withMessage (String::fromUTF8 ("Ces plugins ont fermé Rack pendant la recherche :\n") + bloques.joinIntoString ("\n"))
                                        .withButton (String::fromUTF8 ("Réessayer"), 1)
                                        .withButton ("Ignorer", 0)
                                        .withAssociatedComponent (this),
                                    [moi = SafePointer<Rack> (this)] (int choix)
                                    {
                                        if (choix != 1 || moi == nullptr)
                                            return;
                                        moi->connus.clearBlacklistedFiles();
                                        moi->derniereRecherche.clear();
                                        moi->actualiser();
                                    });
    }

    void ajouterPlaces()
    {
        const auto premiere = places.empty();
        for (auto& d : connus.getTypes())
            if (estNeuralDsp (d) && std::none_of (places.begin(), places.end(), [&] (auto& p) { return p->description.isDuplicateOf (d); }))
            {
                auto p = std::make_unique<Place>();
                p->description = d;
                places.push_back (std::move (p));
            }

        std::sort (places.begin(), places.end(), [] (auto& a, auto& b) { return nomCourt (a->description.name).compareNatural (nomCourt (b->description.name)) < 0; });
        std::vector<Onglets::Entree> entrees;
        for (auto& p : places)
            entrees.push_back ({ p->nomFichier(), nomCourt (p->description.name), iconePlugin (p->nomFichier()) });
        onglets.definir (entrees);
        if (surMinimum)
            surMinimum();

        if (courant != nullptr)
            return;
        message.setText (places.empty() ? String::fromUTF8 ("Aucun plugin Neural DSP trouvé dans le dossier VST3.") : "Choisis un plugin ou un preset.", dontSendNotification);

        // « chargement » encore rempli = l'appli s'est fermée brutalement sur ce plugin : on ne le rouvre pas seul.
        if (premiere && reglages.getValue ("chargement").isEmpty())
            for (auto& p : places)
                if (p->description.createIdentifierString() == reglages.getValue ("dernier"))
                    return choisir (*p);
    }

    void actualiserPresets()
    {
        StringArray noms;
        for (auto& p : places)
            noms.add (p->nomFichier());
        panneau.actualiser (noms);
    }

    Place* trouver (const String& nomFichier)
    {
        for (auto& p : places)
            if (p->nomFichier() == nomFichier)
                return p.get();
        return nullptr;
    }

    void demander (const Preset& preset)
    {
        auto* p = trouver (preset.plugin);
        if (p == nullptr)
            return;
        enAttente = preset;
        etatEnAttente.reset(); // le dernier choix l'emporte
        if (p == courant && ! occupe)
            appliquerPreset();
        else
            choisir (*p);
    }

    void appliquerPreset()
    {
        const auto preset = std::exchange (enAttente, std::nullopt);
        if (! preset || courant == nullptr || courant->nomFichier() != preset->plugin)
            return;

        MemoryBlock etat, fichier;
        courant->instance->getStateInformation (etat);
        if (preset->fichier.getSize() < 4 * 1024 * 1024)
            preset->fichier.loadFileAsData (fichier);
        const auto nouveau = etatAvecPreset (etat, fichier, preset->fichier.hashCode64());
        if (nouveau.isEmpty())
            return alerte (String::fromUTF8 ("Preset non chargé"), String::fromUTF8 ("Le format de « ") + preset->nom() + String::fromUTF8 (" » n'est pas reconnu."));
        courant->instance->setStateInformation (nouveau.getData(), (int) nouveau.getSize());
        relirePlusTard (preset->fichier.hashCode64());
    }

    // Le plugin applique son état en différé : lu tout de suite, il donne encore l'ancien preset.
    // Il se croit aussi « modifié » (*) quand les réglages bougent au chargement : on efface la marque sur son état
    // du moment, donc sans annuler un réglage que l'utilisateur vient de toucher.
    void relirePlusTard (juce::int64 uidApplique, int essais = 3)
    {
        Timer::callAfterDelay (400, [moi = SafePointer<Rack> (this), place = courant, uidApplique, essais, numero = ++relecture]
        {
            if (moi == nullptr || moi->courant != place || moi->relecture != numero)
                return;
            MemoryBlock etat;
            place->instance->getStateInformation (etat);
            const auto affiche = presetAffiche (etat);
            moi->montrerPreset (affiche);
            if (uidApplique == 0 || affiche.uid != uidApplique || ! affiche.modifie)
                return;
            const auto propre = etatSansAsterisque (etat);
            place->instance->setStateInformation (propre.getData(), (int) propre.getSize());
            if (essais > 1)
                moi->relirePlusTard (uidApplique, essais - 1);
        });
    }

    // Un preset choisi ou un bouton tourné dans le plugin : on relit son nom une fois le calme revenu.
    void surveiller()
    {
        if (studio.ecritureEnEchec())
            enregistrer(); // arrête et prévient tout de suite, sans attendre la fin du morceau
        protegerBoucles();
        if (reglageBouge.exchange (false))
        {
            aRelire = true;
            suivreLatence();
        }
        else if (std::exchange (aRelire, false) && ! occupe)
            lirePreset();
    }

    void lirePreset()
    {
        if (courant == nullptr)
            return;
        MemoryBlock etat;
        courant->instance->getStateInformation (etat);
        montrerPreset (presetAffiche (etat));
        garderEtat (*courant, etat); // un plugin qui plante emporte Rack ; un échec sera signalé à la fermeture du plugin
    }

    bool garderEtat (const Place& p, const MemoryBlock& etat) const { return etat.isEmpty() || fichierEtat (dossier(), p.description).replaceWithData (etat.getData(), etat.getSize()); }

    void montrerPreset (const PresetAffiche& affiche)
    {
        if (std::exchange (presetDuFond, affiche.uid) != affiche.uid)
            photographierFond (900);
        const auto* p = panneau.surligner (affiche.uid);
        nomPreset = p == nullptr ? String() : p->nom();
        clePreset = p == nullptr ? String() : p->cle();
        commandes.montrerPreset (p == nullptr ? "Aucun preset" : p->nom() + (affiche.modifie ? " *" : ""), nomCourt (courant->description.name));
    }

    // Appelés depuis n'importe quel fil, audio compris : on ne fait que lever un drapeau.
    void audioProcessorParameterChanged (AudioProcessor*, int, float) override       { reglageBouge = true; }
    void audioProcessorChanged (AudioProcessor*, const ChangeDetails&) override      { reglageBouge = true; }

    void choisir (Place& p)
    {
        if (occupe || courant == &p)
            return;

        occupe = true;
        accorder (false);
        quitterCourant();
        onglets.activer (p.nomFichier());
        commandes.montrerPreset ("Chargement...", nomCourt (p.description.name));
        message.setText ("Chargement de " + nomCourt (p.description.name) + "...", dontSendNotification);
        message.setVisible (true);

        // Laisse le message s'afficher : le chargement bloque ensuite l'interface.
        Timer::callAfterDelay (30, [moi = SafePointer<Rack> (this), &p] { if (moi != nullptr) moi->ouvrir (p); });
    }

    void ouvrir (Place& p)
    {
        reglages.setValue ("chargement", p.description.name);
        reglages.saveIfNeeded();

        // Le son d'une session n'est donné qu'à son plugin, et abandonné s'il ne s'ouvre pas.
        const auto etatSession = etatEnAttente && etatEnAttente->first == p.nomFichier() ? std::exchange (etatEnAttente, std::nullopt) : std::nullopt;
        String erreur;
        auto presetApplique = false;
        if (p.instance == nullptr)
        {
            const auto config = audioManager.getAudioDeviceSetup();
            p.instance = formats.createPluginInstance (p.description,
                                                       config.sampleRate > 0 ? config.sampleRate : 48000.0,
                                                       config.bufferSize > 0 ? config.bufferSize : 512, erreur);
            MemoryBlock etat;
            if (p.instance != nullptr && fichierEtat (dossier(), p.description).loadFileAsData (etat) && ! etat.isEmpty())
                p.instance->setStateInformation (etat.getData(), (int) etat.getSize());
        }

        if (p.instance != nullptr)
        {
            courant = &p;
            p.instance->addListener (this);
            p.instance->setPlayHead (&sortieAudio.playHead());
            presetApplique = enAttente.has_value();
            if (etatSession)
                p.instance->setStateInformation (etatSession->second.getData(), (int) etatSession->second.getSize());
            appliquerPreset();
            brancher();
            editeur.reset (p.instance->createEditorAndMakeActive());
            if (editeur == nullptr)
                editeur = std::make_unique<GenericAudioProcessorEditor> (*p.instance);
            message.setVisible (false);
            if (p.tailleNaturelle.isOrigin())
                p.tailleNaturelle = { editeur->getWidth(), editeur->getHeight() };
            tailleNaturelle = p.tailleNaturelle;
            addAndMakeVisible (*editeur);
            ajuster();
            preparerFond();
            reglages.setValue ("dernier", p.description.createIdentifierString());
        }
        else
        {
            enAttente.reset();
            onglets.activer ({});
            commandes.montrerPreset ({}, {});
            message.setText ("Impossible de charger " + p.description.name + ".\n" + erreur, dontSendNotification);
        }

        reglages.setValue ("chargement", "");
        reglages.saveIfNeeded();
        occupe = false;

        // Un autre preset ou une session a pu être demandé pendant le chargement.
        if (enAttente)
            demander (Preset (*enAttente));
        else if (auto* suivant = etatEnAttente ? trouver (etatEnAttente->first) : nullptr)
            choisir (*suivant);
        else if (courant != nullptr && ! presetApplique)
            relirePlusTard (0);
    }

    void quitterCourant()
    {
        if (courant == nullptr)
            return;

        auto& p = *std::exchange (courant, nullptr);
        p.instance->removeListener (this);
        sortieAudio.changerPlugin (nullptr);
        p.instance->setPlayHead (nullptr);
        if (editeur != nullptr && editeur->isResizable())
        {
            // Le plugin mémorise sa dernière taille : on lui rend la sienne avant de le fermer.
            const ScopedValueSetter<bool> enCours (placement, true);
            editeur->setSize (tailleNaturelle.x, tailleNaturelle.y);
        }
        editeur.reset();

        MemoryBlock etat;
        p.instance->getStateInformation (etat);
        if (! garderEtat (p, etat))
            alerte (String::fromUTF8 ("Réglages non enregistrés"), fichierEtat (dossier(), p.description).getFullPathName());
    }

    void appliquerStyle()
    {
        couleurs::choisir (affichage.style);
        if (auto* style = dynamic_cast<Style*> (&LookAndFeel::getDefaultLookAndFeel()))
            style->reprendre();
        sendLookAndFeelChange();
        message.setColour (Label::textColourId, couleurs::texte);
        repaint();
    }

    File fichierFond (const Place& p) const { return dossier().getChildFile ("ambiances").getChildFile (File::createLegalFileName (p.nomFichier()) + ".png"); }

    // Le fond vu la dernière fois sert tout de suite ; il est repris une fois l'interface du plugin dessinée.
    void preparerFond()
    {
        fondPlugin = ImageFileFormat::loadFrom (fichierFond (*courant));
        repaint();
        photographierFond (1500);
    }

    // Un preset peut changer l'ampli affiché, donc les couleurs. Seule la dernière demande compte.
    void photographierFond (int delai)
    {
        if (affichage.style != couleurs::plugin || courant == nullptr)
            return;
        Timer::callAfterDelay (delai, [moi = SafePointer<Rack> (this), place = courant, numero = ++photo]
        {
            if (moi == nullptr || moi->photo != numero || moi->courant != place || moi->editeur == nullptr || moi->accordeur.isVisible())
                return;
            const auto fond = ambiance (capturerPlugin (*moi->editeur));
            if (! fond.isValid())
                return;
            moi->fondPlugin = fond;
            moi->repaint();
            const auto fichier = moi->fichierFond (*place);
            fichier.getParentDirectory().createDirectory();
            fichier.deleteFile();
            FileOutputStream sortie (fichier);
            if (sortie.openedOk())
                PNGImageFormat().writeImageToStream (fond, sortie);
        });
    }

    void disposer()
    {
        affichage.ecrire (reglages);
        onglets.appliquer (affichage);
        commandes.appliquer (affichage);
        panneau.appliquer (affichage);

        // Montrer ou cacher un élément change la fenêtre, pas l'échelle du plugin, tant que l'écran le permet.
        if (surMinimum)
        {
            const ScopedValueSetter<bool> interne (changementInterne, true);
            surMinimum();
        }
        ajuster();
    }

    // Place prise autour du plugin.
    Point<int> habillage() const
    {
        const auto e = onglets.epaisseur();
        return { (affichage.colonne ? e : 0) + (affichage.panneau ? affichage.largeurPanneau : 0), (affichage.colonne ? 0 : e) + Commandes::hauteur + (affichage.studio ? vueStudio.hauteur() : 0) };
    }

    Rectangle<int> zonePlugin() const
    {
        const auto h = habillage();
        return { affichage.colonne ? onglets.epaisseur() + (affichage.panneau && ! affichage.panneauADroite ? affichage.largeurPanneau : 0)
                                   : (affichage.panneau && ! affichage.panneauADroite ? affichage.largeurPanneau : 0),
                 (affichage.colonne ? 0 : onglets.epaisseur()) + (affichage.commandesEnBas ? 0 : Commandes::hauteur),
                 jmax (0, getWidth() - h.x), jmax (0, getHeight() - h.y + (affichage.studio ? vueStudio.hauteur() - vueStudio.getHeight() : 0)) };
    }

    bool agrandie() const
    {
        const auto* fenetre = findParentComponentOfClass<ResizableWindow>();
        return fenetre != nullptr && (fenetre->isFullScreen() || fenetre->isKioskMode());
    }

    bool etirable() const { return editeur == nullptr || editeur->isResizable(); }
    Point<int> naturelle() const { return editeur != nullptr && tailleNaturelle.x > 0 && tailleNaturelle.y > 0 ? tailleNaturelle : Point<int> (largeurPlugin, hauteurPlugin); }

    // Hauteur d'un plugin qui tient dans la place actuelle, sans les bandes.
    int hauteurVisible() const { return jmin (zonePlugin().getHeight(), roundToInt ((double) zonePlugin().getWidth() * naturelle().y / naturelle().x)); }

    Cadrage cadrage() const
    {
        const auto h = habillage();
        const auto complet = affichage.studio ? vueStudio.hauteur() : 0;
        Point<int> maximum (16000, 16000);
        if (const auto ecran = zoneEcran())
        {
            const auto utile = tailleCadre().subtractedFrom (*ecran);
            maximum = { utile.getWidth(), utile.getHeight() };
        }
        return Cadrage { tailleMinimale(), maximum, (double) naturelle().x / naturelle().y, h.x, h.y - complet, affichage.studio ? VueStudio::hauteurBarre : 0, complet }.caler();
    }

    // Vrai : le plugin s'adapte à la fenêtre. Faux : la fenêtre suit le plugin.
    bool adapter() const { return tailleLibre || agrandie(); }

    void changerTaille (int l, int h)
    {
        const ScopedValueSetter<bool> interne (changementInterne, true);
        derniereTaille = { l, h };
        if (l == getWidth() && h == getHeight())
            resized();
        else
            setSize (l, h);
    }

    void placerEditeur (Rectangle<int> zone)
    {
        if (editeur->isResizable() && ! zone.isEmpty() && tailleNaturelle.x > 0 && tailleNaturelle.y > 0)
        {
            const auto ajustee = jmin ((double) zone.getWidth() / tailleNaturelle.x, (double) zone.getHeight() / tailleNaturelle.y);
            const auto echelle = adapter() ? ajustee : jmin (1.0, ajustee); // réduit si l'écran est trop petit
            const Point<int> voulue (roundToInt (tailleNaturelle.x * echelle), roundToInt (tailleNaturelle.y * echelle));
            if (voulue != Point<int> (editeur->getWidth(), editeur->getHeight()))
            {
                const ScopedValueSetter<bool> enCours (placement, true);
                derniereDemande = Time::getMillisecondCounter();
                editeur->setSize (voulue.x, voulue.y);
            }
        }
        centrerEditeur (zone);
    }

    void centrerEditeur (Rectangle<int> zone)
    {
        const ScopedValueSetter<bool> enCours (placement, true);
        editeur->setTopLeftPosition (zone.getX() + jmax (0, zone.getWidth() - editeur->getWidth()) / 2,
                                     zone.getY() + jmax (0, zone.getHeight() - editeur->getHeight()) / 2);
    }

    void ouvrirAffichage()
    {
        PopupMenu menu, style, contenu, taille, place, commande, cote, lignes;
        const auto choix = [this] (PopupMenu& m, const char* texte, auto& variable, auto valeur)
        {
            m.addItem (String::fromUTF8 (texte), true, variable == valeur, [this, &variable, valeur] { variable = valeur; disposer(); });
        };
        for (auto [nom, valeur] : { std::pair { "Couleur du plugin", couleurs::plugin }, std::pair { "Tolex", couleurs::tolex }, std::pair { "Bleu nuit", couleurs::nuit }, std::pair { "Clair", couleurs::clair } })
            style.addItem (nom, true, affichage.style == valeur, [this, v = (int) valeur] { affichage.style = v; appliquerStyle(); disposer(); photographierFond (100); });
        choix (contenu, "Icône et nom", affichage.contenu, (int) Affichage::iconeEtNom);
        choix (contenu, "Icône seule", affichage.contenu, (int) Affichage::iconeSeule);
        choix (contenu, "Nom seul", affichage.contenu, (int) Affichage::nomSeul);
        choix (taille, "Grande", affichage.petit, false);
        choix (taille, "Petite", affichage.petit, true);
        choix (place, "En haut", affichage.colonne, false);
        choix (place, "En colonne à gauche", affichage.colonne, true);
        choix (commande, "En haut", affichage.commandesEnBas, false);
        choix (commande, "En bas", affichage.commandesEnBas, true);
        choix (cote, "À gauche", affichage.panneauADroite, false);
        choix (cote, "À droite", affichage.panneauADroite, true);
        choix (lignes, "Normales", affichage.compact, false);
        choix (lignes, "Compactes", affichage.compact, true);

        menu.addSubMenu ("Style", style);
        menu.addSectionHeader ("Plugins");
        menu.addSubMenu ("Contenu", contenu);
        menu.addSubMenu ("Taille", taille);
        menu.addSubMenu ("Place", place);
        menu.addSectionHeader ("Commandes");
        menu.addSubMenu ("Place", commande);
        for (auto [texte, variable] : { std::pair { "Nom du preset et flèches", &affichage.preset }, std::pair { "Niveaux d'entrée et de sortie", &affichage.niveaux } })
            menu.addItem (String::fromUTF8 (texte), true, *variable, [this, v = variable] { *v = ! *v; disposer(); });
        menu.addSectionHeader ("Presets");
        menu.addSubMenu (String::fromUTF8 ("Côté"), cote);
        menu.addSubMenu ("Lignes", lignes);
        menu.addSeparator();
        menu.addItem (String::fromUTF8 ("Rétablir l'affichage d'origine"), [this]
        {
            affichage = {};
            appliquerStyle();
            tailleLibre = false;
            reglages.setValue ("tailleLibre", false);
            disposer();
        });
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (commandes.affichage));
    }

public:
    // La fenêtre épouse le plugin et reste entièrement sur l'écran, cadre Windows compris.
    void ajuster()
    {
        if (agrandie())
            return resized();

        const auto taille = cadrage().epouser (tailleLibre && etirable() ? hauteurVoulue : naturelle().y);
        changerTaille (taille.x, taille.y);
        if (const auto ecran = zoneEcran())
        {
            const auto cadre = tailleCadre();
            auto* fenetre = getTopLevelComponent();
            fenetre->setTopLeftPosition (fenetre->getBounds().constrainedWithin (cadre.subtractedFrom (*ecran)).getPosition());
        }
    }

    // Taille du contenu quand l'utilisateur tire un bord de la fenêtre.
    Point<int> tirer (Point<int> voulue, bool enLargeur, bool enHauteur) const { return etirable() ? cadrage().tirer (voulue, enLargeur, enHauteur) : voulue; }

    std::optional<Rectangle<int>> zoneEcran() const
    {
        const auto* ecran = getPeer() != nullptr ? Desktop::getInstance().getDisplays().getDisplayForRect (getTopLevelComponent()->getBounds()) : nullptr;
        return ecran != nullptr ? std::optional (ecran->userBounds.toNearestInt()) : std::nullopt;
    }

    BorderSize<int> tailleCadre() const
    {
        const auto* pair = getPeer();
        const auto cadre = pair != nullptr ? pair->getFrameSizeIfPresent() : ComponentPeer::OptionalBorderSize();
        return cadre ? *cadre : BorderSize<int>();
    }

private:
    void brancher()
    {
        sortieAudio.changerPlugin (muet || courant == nullptr ? nullptr : courant->instance.get());
        suivreLatence();
    }

    // Connue seulement une fois le plugin préparé, et changée par certains de ses réglages.
    void suivreLatence() { if (courant != nullptr) sortieAudio.changerLatencePlugin (courant->instance->getLatencySamples()); }

    // La fenêtre native du plugin passerait par-dessus l'accordeur : on la cache.
    void accorder (bool oui)
    {
        if (oui == accordeur.isVisible())
            return;
        accordeur.setVisible (oui);
        if (editeur != nullptr)
            editeur->setVisible (! oui);
        message.setVisible (! oui && courant == nullptr);
        commandes.montrerAccordeur (oui);
        if (! oui)
            photographierFond (900); // reprise impossible tant que l'accordeur cachait le plugin
        repaint();
    }

    void couper (bool oui)
    {
        muet = oui;
        reglages.setValue ("muet", muet);
        commandes.montrerSon (muet);
        brancher();
    }

    //================================================================ studio
    void brancherStudio()
    {
        vueStudio.surHauteur     = [this] { if (affichage.studio) disposer(); };
        vueStudio.surModif       = [this] { sessionModifiee = true; vueStudio.nommerSession (session.getFileName(), true); };
        vueStudio.surEnregistrer = [this] { enregistrer(); };
        vueStudio.surDossier     = [this] { dossierEnregistrements().createDirectory(); dossierEnregistrements().startAsProcess(); };
        vueStudio.surSession     = [this] { ouvrirMenuSession(); };
        vueStudio.surExport      = [this] (Boucle& b) { exporter (b.nom, sessions::rendre (b)); };
        vueStudio.detailCourant  = [this] { return courant == nullptr ? String() : nomCourt (courant->description.name) + (nomPreset.isEmpty() ? "" : ", " + nomPreset); };
        pedalier.surAction       = [this] (int a) { agir (a); };
        pedalier.surPreset       = [this] (const String& cle) { panneau.choisirCle (cle); };

        auto& m = studio.metronome;
        m.choisirMesure (reglages.getIntValue ("metronome.mesure", 2));
        m.bpm = jlimit (40.0, 240.0, reglages.getDoubleValue ("metronome.bpm", 120.0));
        m.son = jlimit (0, 5, reglages.getIntValue ("metronome.son"));
        m.subdivision = jlimit (1, 4, reglages.getIntValue ("metronome.rythme", 1));
        m.volume = jlimit (0.0f, 1.0f, (float) reglages.getDoubleValue ("metronome.volume", 0.6));
        m.pan = jlimit (-1.0f, 1.0f, (float) reglages.getDoubleValue ("metronome.pan"));
        m.decompte = reglages.getBoolValue ("metronome.decompte", true);

        // Les boucles non enregistrées de la dernière fois sont rendues, à l'arrêt.
        Timer::callAfterDelay (800, [moi = SafePointer<Rack> (this)] { if (moi != nullptr) moi->reprendre(); });
    }

    void agir (int action)
    {
        switch (action)
        {
            case Pedalier::boucler:         return vueStudio.boucler();
            case Pedalier::superposer:      return vueStudio.superposerDerniere();
            case Pedalier::annuler:         return vueStudio.annulerDerniere();
            case Pedalier::lireOuArreter:   return studio.lireOuArreter();
            case Pedalier::enregistrer:     return enregistrer();
            case Pedalier::metronome:       return vueStudio.basculerMetronome();
            case Pedalier::tap:             return vueStudio.taper();
            case Pedalier::presetPrecedent: return panneau.avancer (-1);
            case Pedalier::presetSuivant:   return panneau.avancer (1);
            case Pedalier::accordeur:       if (! occupe) accorder (! accordeur.isVisible()); return;
            case Pedalier::couperSon:       return couper (! muet);
            default: break;
        }
    }

public:
    // Raccourcis du studio, seulement quand il est affiché.
    bool touche (const KeyPress& k)
    {
        if (k == KeyPress::escapeKey && accordeur.isVisible())
        {
            accorder (false);
            return true;
        }
        if (! affichage.studio || k.getModifiers().isAnyModifierKeyDown())
            return false;
        const auto c = CharacterFunctions::toUpperCase ((juce_wchar) k.getKeyCode());
        const auto action = k == KeyPress::spaceKey ? (int) Pedalier::boucler : c == 'R' ? (int) Pedalier::enregistrer : c == 'M' ? (int) Pedalier::metronome
                          : c == 'T' ? (int) Pedalier::tap : c == 'S' ? (int) Pedalier::lireOuArreter : c == 'C' ? (int) Pedalier::superposer : k == KeyPress::backspaceKey ? (int) Pedalier::annuler : -1;
        if (action < 0)
            return false;
        agir (action);
        return true;
    }

private:
    File dossierMusique() const
    {
        const auto choisi = reglages.getValue ("dossierMusique");
        return choisi.isNotEmpty() ? File (choisi) : File::getSpecialLocation (File::userMusicDirectory).getChildFile ("Rack");
    }

    File dossierSessions() const { return dossierMusique().getChildFile ("Sessions"); }
    File dossierEnregistrements() const { return dossierMusique().getChildFile ("Enregistrements"); }
    File dossierReprise() const  { return dossier().getChildFile ("reprise"); }

    void enregistrer()
    {
        if (studio.enregistrementEnCours())
        {
            if (! studio.arreterEnregistrement())
                alerte ("Enregistrement incomplet", String::fromUTF8 ("Le disque n'a pas suivi ou est plein : il manque des passages dans cette prise."));
            return;
        }
        const auto nom = File::createLegalFileName (Time::getCurrentTime().formatted ("%Y-%m-%d %Hh%Mm%S ") + vueStudio.detailCourant().replace (", ", " - ")).trimCharactersAtEnd (". "); // refusés par Windows en fin de dossier
        const auto prise = dossierEnregistrements().getChildFile (nom);
        const auto erreur = studio.commencerEnregistrement (prise.getChildFile ("Son final.wav"), prise.getChildFile ("Guitare brute.wav"));
        if (erreur.isNotEmpty())
            alerte (String::fromUTF8 ("Enregistrement impossible"), erreur);
    }

    void exporter (const String& nom, AudioBuffer<float> rendu)
    {
        if (rendu.getNumSamples() == 0)
            return alerte ("Export", String::fromUTF8 ("Aucune boucle audible à exporter."));
        choixFichier = std::make_unique<FileChooser> ("Exporter en WAV", dossierMusique().getChildFile (File::createLegalFileName (nom) + ".wav"), "*.wav");
        dossierMusique().createDirectory();
        choixFichier->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                                   [this, son = std::move (rendu), hz = studio.frequence()] (const FileChooser& c)
                                   {
                                       if (const auto f = c.getResult(); f != File() && ! sessions::ecrireWav (sessions::nomWav (f), son, hz, 24))
                                           alerte ("Export impossible", f.getFullPathName());
                                   });
    }

    void ouvrirMenuSession()
    {
        PopupMenu m, ouvrir, pedales;
        for (auto& d : dossierSessions().findChildFiles (File::findDirectories, false))
            if (d.getChildFile ("session.xml").existsAsFile() && ! d.getFileName().endsWith (".nouveau") && ! d.getFileName().endsWith (".ancien"))
                ouvrir.addItem (d.getFileName(), true, d == session, [this, cible = d] { siBouclesGardees ([this, cible] { chargerSession (cible); }); });
        const auto ajouterPedale = [&pedales] (const String& nom, bool attend, const String& pedale, std::function<void()> apprendre, std::function<void()> oublier)
        {
            PopupMenu p;
            p.addItem (String::fromUTF8 ("Apprendre : appuie ensuite sur la pédale"), std::move (apprendre));
            p.addItem ("Oublier", std::move (oublier));
            pedales.addSubMenu (nom + "  (" + (attend ? String::fromUTF8 ("en attente d'une pédale") : pedale) + ")", p);
        };
        for (int a = 0; a < Pedalier::nombre; ++a)
            ajouterPedale (Pedalier::nom (a), pedalier.apprentissage() == a, pedalier.decrire (a), [this, a] { pedalier.apprendre (a); }, [this, a] { pedalier.oublier (a); });
        if (clePreset.isNotEmpty())
        {
            pedales.addSeparator();
            ajouterPedale (String::fromUTF8 ("Rappeler « ") + nomPreset + String::fromUTF8 (" »"), pedalier.apprend (clePreset), pedalier.decrirePreset (clePreset),
                           [this, cle = clePreset] { pedalier.apprendrePreset (cle); }, [this, cle = clePreset] { pedalier.oublierPreset (cle); });
        }
        const auto vide = studio.liste().empty();
        m.addItem ("Nouvelle session", [this] { siBouclesGardees ([this] { studio.toutSupprimer(); poserSession ({}); }); });
        m.addSubMenu ("Ouvrir", ouvrir, ouvrir.getNumItems() > 0);
        m.addItem ("Enregistrer la session", ! vide, false, [this] { if (session == File()) demanderNom(); else sauverSession (session); });
        m.addItem ("Enregistrer sous...", ! vide, false, [this] { demanderNom(); });
        m.addSeparator();
        m.addItem (String::fromUTF8 ("Exporter le mélange en WAV..."), ! vide, false, [this] { exporter (session == File() ? "Boucles" : session.getFileName(), sessions::rendreMix (studio)); });
        m.addItem ("Importer un WAV comme boucle...", studio.enCours() == nullptr, false, [this] { importer(); });
        m.addItem ("Changer le dossier des enregistrements...", [this] { choisirDossier(); });
        m.addSubMenu (String::fromUTF8 ("Pédalier MIDI"), pedales);
        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (vueStudio.localAreaToGlobal (vueStudio.zoneSession())));
    }

    void importer()
    {
        choixFichier = std::make_unique<FileChooser> ("Importer un WAV comme boucle", dossierMusique(), "*.wav");
        choixFichier->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                   [this] (const FileChooser& c)
                                   {
                                       if (c.getResult() == File())
                                           return;
                                       if (const auto erreur = studio.enCours() != nullptr ? "Finis d'abord la boucle en cours." : sessions::importer (studio, c.getResult()); erreur.isNotEmpty())
                                           return alerte ("Import impossible", erreur);
                                       vueStudio.surModif();
                                   });
    }

    void choisirDossier()
    {
        choixFichier = std::make_unique<FileChooser> ("Dossier des enregistrements et des sessions", dossierMusique());
        choixFichier->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                                   [this] (const FileChooser& c) { if (c.getResult().isDirectory()) reglages.setValue ("dossierMusique", c.getResult().getFullPathName()); });
    }

    void siBouclesGardees (std::function<void()> suite)
    {
        if (! sessionModifiee || studio.liste().empty())
            return suite();
        AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon).withTitle (String::fromUTF8 ("Abandonner les boucles actuelles ?"))
                                    .withMessage (String::fromUTF8 ("La session en cours a des changements non enregistrés."))
                                    .withButton ("Abandonner", 1).withButton ("Annuler", 0).withAssociatedComponent (this),
                                [moi = SafePointer<Rack> (this), suite] (int choix) { if (choix == 1 && moi != nullptr) suite(); });
    }

    void demanderNom()
    {
        fenetreNom = std::make_unique<AlertWindow> ("Enregistrer la session", "", MessageBoxIconType::NoIcon, this);
        fenetreNom->addTextEditor ("nom", session == File() ? Time::getCurrentTime().formatted ("Session du %d-%m %Hh%M") : session.getFileName(), "Nom");
        fenetreNom->addButton ("Enregistrer", 1, KeyPress (KeyPress::returnKey));
        fenetreNom->addButton ("Annuler", 0, KeyPress (KeyPress::escapeKey));
        fenetreNom->enterModalState (true, ModalCallbackFunction::create ([moi = SafePointer<Rack> (this)] (int choix)
        {
            if (moi == nullptr || moi->fenetreNom == nullptr)
                return;
            auto nom = File::createLegalFileName (moi->fenetreNom->getTextEditorContents ("nom").trim()).trimCharactersAtEnd (". ");
            if (nom.endsWithIgnoreCase (".nouveau") || nom.endsWithIgnoreCase (".ancien"))
                nom = nom.replaceCharacter ('.', ' '); // réservés au remplacement d'une session
            moi->fenetreNom.reset();
            if (choix != 1 || nom.isEmpty())
                return;
            const auto cible = moi->dossierSessions().getChildFile (nom);
            if (! cible.exists() || cible == moi->session)
                return moi->sauverSession (cible);
            AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon).withTitle (String::fromUTF8 ("Remplacer « ") + nom + String::fromUTF8 (" » ?"))
                                        .withMessage (String::fromUTF8 ("Une session porte déjà ce nom.")).withButton ("Remplacer", 1).withButton ("Annuler", 0).withAssociatedComponent (moi),
                                    [moi, cible] (int c) { if (c == 1 && moi != nullptr) moi->sauverSession (cible); });
        }));
    }

    bool ecrireSession (const File& cible)
    {
        MemoryBlock etat;
        if (courant != nullptr)
            courant->instance->getStateInformation (etat);
        cible.getParentDirectory().createDirectory();
        return sessions::sauver (studio, cible, courant != nullptr ? courant->nomFichier() : String(), etat);
    }

    void sauverSession (const File& cible)
    {
        if (ecrireSession (cible))
            poserSession (cible);
        else
            alerte (String::fromUTF8 ("Session non enregistrée"), cible.getFullPathName());
    }

    void poserSession (const File& d)
    {
        session = d;
        sessionModifiee = false;
        prisesGardees.clear();
        if (std::exchange (repriseRendue, false))
            dossierReprise().deleteRecursively(); // enregistrée ou abandonnée : elle n'a plus à revenir
        vueStudio.actualiserTout();
        vueStudio.nommerSession (d == File() ? String() : d.getFileName(), false);
    }

    bool chargerSession (const File& d)
    {
        vueStudio.vider(); // ses lignes désignent les boucles qui vont disparaître
        const auto c = sessions::charger (studio, d);
        vueStudio.actualiserTout();
        if (c.erreur.isNotEmpty())
        {
            alerte (String::fromUTF8 ("Session non ouverte"), c.erreur);
            return false;
        }
        poserSession (d);
        if (auto* p = trouver (c.plugin); p != nullptr && ! c.etatPlugin.isEmpty())
        {
            enAttente.reset();
            if (p == courant)
                p->instance->setStateInformation (c.etatPlugin.getData(), (int) c.etatPlugin.getSize());
            else
            {
                etatEnAttente.emplace (c.plugin, c.etatPlugin);
                choisir (*p);
            }
            reglageBouge = true;
        }
        return true;
    }

    // À la fermeture, des boucles non enregistrées ne sont jamais perdues.
    void garderReprise()
    {
        const auto& m = studio.metronome;
        reglages.setValue ("metronome.mesure", m.mesure.load());
        reglages.setValue ("metronome.bpm", m.bpm.load());
        reglages.setValue ("metronome.son", m.son.load());
        reglages.setValue ("metronome.rythme", m.subdivision.load());
        reglages.setValue ("metronome.volume", m.volume.load());
        reglages.setValue ("metronome.pan", m.pan.load());
        reglages.setValue ("metronome.decompte", m.decompte.load());
        if (sessionModifiee && ! studio.liste().empty())
            garderBoucles();
        else if (repriseRendue)
            dossierReprise().deleteRecursively();
    }

    bool garderBoucles()
    {
        if (! repriseRendue)
            sessions::mettreDeCote (dossierReprise()); // une reprise jamais relue n'est pas remplacée
        const auto ecrite = ecrireSession (dossierReprise());
        repriseRendue = repriseRendue || ecrite;
        return ecrite;
    }

    std::vector<std::shared_ptr<Prise>> toutesLesPrises() const
    {
        std::vector<std::shared_ptr<Prise>> p;
        for (auto& b : studio.liste())
            p.insert (p.end(), b->prises.begin(), b->prises.end());
        return p;
    }

    // Un plugin qui plante emporte Rack : chaque boucle ou couche finie est aussitôt copiée sur le disque.
    // shortcut: copie faite sur le fil de l'interface, à passer sur un autre si de longues boucles la figent.
    void protegerBoucles()
    {
        const auto& liste = studio.liste();
        if (! sessionModifiee || occupe || std::any_of (liste.begin(), liste.end(), [] (auto& b) { return b->etat != Boucle::joue; }))
            return;
        auto prises = toutesLesPrises();
        if (prises == prisesGardees)
            return;
        prisesGardees = std::move (prises);
        if (! liste.empty())
        {
            if (! garderBoucles())
                alerte (String::fromUTF8 ("Boucles non protégées"), String::fromUTF8 ("Un plantage les ferait perdre. Impossible d'écrire dans ") + dossierReprise().getFullPathName());
        }
        else if (std::exchange (repriseRendue, false))
            dossierReprise().deleteRecursively(); // toutes supprimées par l'utilisateur
    }

    void reprendre()
    {
        if (repriseRendue || ! dossierReprise().getChildFile ("session.xml").existsAsFile() || ! studio.liste().empty() || studio.frequence() <= 0)
            return;
        vueStudio.vider();
        const auto c = sessions::charger (studio, dossierReprise());
        vueStudio.actualiserTout();
        if (c.erreur.isNotEmpty())
            return alerte (String::fromUTF8 ("Boucles de la dernière fois non reprises"), c.erreur + String::fromUTF8 ("\nElles restent dans ") + sessions::mettreDeCote (dossierReprise()).getFullPathName());
        repriseRendue = true; // le dossier reste jusqu'au prochain enregistrement : un plantage ne perd rien
        session = File();
        sessionModifiee = true;
        prisesGardees = toutesLesPrises();
        vueStudio.nommerSession ({}, true);
    }

    void suivreFrequence()
    {
        reprendre(); // la carte son n'était peut-être pas branchée au lancement
        if (! sessions::aConvertir (studio))
            return;
        vueStudio.vider();
        sessions::suivreFrequence (studio, dossier().getChildFile ("conversion"));
        vueStudio.actualiserTout();
    }

    void ouvrirReglagesAudio()
    {
        if (fenetreAudio == nullptr)
        {
            fenetreAudio = std::make_unique<Reglages> (audioManager);
            fenetreAudio->surFermeture = [moi = SafePointer<Rack> (this)] { if (moi != nullptr) moi->fenetreAudio.reset(); };
            fenetreAudio->surTouche = [this] (const KeyPress& k) { return touche (k); };
            fenetreAudio->setCentrePosition (getScreenBounds().getCentre());
            // Associé à Rack : au-dessus de lui, mais pas des autres applis.
            fenetreAudio->addToDesktop (DesktopWindowOptions().withStyleFlags (ComponentPeer::windowHasDropShadow).withAssociatedComponent (this));
            fenetreAudio->setVisible (true);
        }
        fenetreAudio->toFront (true);
    }

    // Premier lancement : l'interface ASIO, à un réglage prudent, plutôt que le micro et les enceintes du PC.
    AudioDeviceManager::AudioDeviceSetup configInitiale()
    {
        AudioDeviceManager::AudioDeviceSetup config;
        for (auto* type : audioManager.getAvailableDeviceTypes())
            if (type->getTypeName() == "ASIO" && ! type->getDeviceNames().isEmpty())
            {
                audioManager.setCurrentAudioDeviceType ("ASIO", false);
                config.inputDeviceName = config.outputDeviceName = type->getDeviceNames()[0];
                config.sampleRate = 48000;
                config.bufferSize = 128;
            }
        return config;
    }

    void changeListenerCallback (ChangeBroadcaster*) override
    {
        suivreFrequence();
        if (auto xml = audioManager.createStateXml())
            reglages.setValue ("audio", xml.get());
    }

    void alerte (const String& titre, const String& texte)
    {
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, titre, texte, "OK", this);
    }

    File dossier() const                { return reglages.getFile().getParentDirectory(); }
    AudioPluginFormat& vst3() const     { return *formats.getFormat (0); }

    PropertiesFile& reglages;
    AudioPluginFormatManager formats;
    KnownPluginList connus;
    std::unique_ptr<PluginDirectoryScanner> recherche;
    std::vector<std::unique_ptr<Place>> places; // adresses stables : les onglets et « courant » pointent dessus
    AudioDeviceManager audioManager;
    AudioProcessorPlayer lecteur;
    Studio studio;
    SortieAudio sortieAudio { lecteur, studio };
    Pedalier pedalier { reglages };
    File session;
    std::optional<std::pair<String, MemoryBlock>> etatEnAttente; // plugin et son d'une session à ouvrir
    String nomPreset, clePreset;
    bool sessionModifiee = false, repriseRendue = false; // repriseRendue : le dossier « reprise » contient les boucles actuelles
    std::vector<std::shared_ptr<Prise>> prisesGardees;   // celles du dossier « reprise »
    std::unique_ptr<FileChooser> choixFichier;
    std::unique_ptr<AlertWindow> fenetreNom;
    std::unique_ptr<AudioProcessorEditor> editeur; // après places : détruit avant les instances
    StringArray derniereRecherche;
    std::optional<Preset> enAttente;
    Panneau panneau { reglages };
    Affichage affichage;
    Image fondPlugin;
    int64 presetDuFond = 0;
    int photo = 0;
    Point<int> tailleNaturelle, derniereTaille;
    int hauteurVoulue = hauteurPlugin, recadrage = 0; // hauteur du plugin choisie par l'utilisateur
    uint32 derniereDemande = 0;
    bool tailleLibre = false, changementInterne = false, placement = false, mene = false, etaitAgrandie = false;
    Onglets onglets { reglages };
    Commandes commandes { audioManager };
    VueStudio vueStudio { studio };
    VueAccordeur accordeur { sortieAudio, reglages };
    std::unique_ptr<Reglages> fenetreAudio;
    TooltipWindow infobulles { nullptr };
    TimedCallback veille { [this] { surveiller(); } };
    std::atomic<bool> reglageBouge { false };
    bool aRelire = false;
    Label message;
    Place* courant = nullptr;
    int relecture = 0;
    bool muet = true, occupe = false;
};

struct Fenetre : DocumentWindow
{
    explicit Fenetre (PropertiesFile& r)
        : DocumentWindow ("Rack", couleurs::fond, allButtons), reglages (r), rack (new Rack (r))
    {
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        setConstrainer (&contrainte);
        rack->surMinimum = [this] { limiter(); };
        limiter();
        rack->surPleinEcran = [this] { basculerPleinEcran(); };
        setContentOwned (rack, true);
        centreWithSize (getWidth(), getHeight());
        const auto position = Point<int> (r.getIntValue ("x", getX()), r.getIntValue ("y", getY()));
        for (auto& ecran : Desktop::getInstance().getDisplays().displays) // la barre de titre doit rester saisissable
            if (const auto vue = ecran.userBounds.toNearestInt().getIntersection ({ position.x, position.y, getWidth(), 40 }); vue.getWidth() > 100 && vue.getHeight() > 20)
                setTopLeftPosition (position);
        setVisible (true);
        if (r.getBoolValue ("agrandie"))
            setFullScreen (true);
        pret = true;
    }

    ~Fenetre() override
    {
        pret = false;
        if (isKioskMode())
            basculerPleinEcran();
        reglages.setValue ("agrandie", isFullScreen());
        if (! isMinimised() && ! isFullScreen()) // sinon la position n'est pas celle de la fenêtre normale
        {
            reglages.setValue ("x", getX());
            reglages.setValue ("y", getY());
            rack->enregistrerTaille();
        }
        clearContentComponent();
    }

    // Le cadre Windows s'ajoute à la taille du contenu.
    void limiter()
    {
        const auto minimum = rack->tailleMinimale();
        const auto cadre = rack->getPeer() != nullptr ? rack->tailleCadre() : BorderSize<int> (35, 10, 10, 10); // valeurs courantes, avant l'affichage
        contrainte.setMinimumSize (minimum.x + cadre.getLeftAndRight(), minimum.y + cadre.getTopAndBottom());
        setBoundsConstrained (getBounds());
    }

    // Une fenêtre agrandie est d'abord restaurée, sinon Windows perd sa taille normale.
    void basculerPleinEcran()
    {
        const auto entrer = ! isKioskMode();
        if (entrer)
        {
            etaitAgrandie = isFullScreen();
            if (etaitAgrandie)
                setFullScreen (false);
        }
        Desktop::getInstance().setKioskModeComponent (entrer ? this : nullptr, false);
        if (! entrer && etaitAgrandie)
            setFullScreen (true);
        rack->ajuster(); // le plugin a pu changer pendant le plein écran
    }

    void resized() override
    {
        DocumentWindow::resized();
        if (pret && ! isMinimised() && ! isKioskMode())
            rack->tailleChangeeParFenetre();
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::F11Key || (k == KeyPress::escapeKey && isKioskMode()))
        {
            basculerPleinEcran();
            return true;
        }
        return rack->touche (k) || DocumentWindow::keyPressed (k);
    }

    void activeWindowStatusChanged() override
    {
        DocumentWindow::activeWindowStatusChanged();
        if (pret && isActiveWindow())
            rack->actualiser();
    }

    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }

    // Un bord tiré garde les proportions du plugin : l'autre dimension suit, sans sortir de l'écran.
    struct Contrainte : ComponentBoundsConstrainer
    {
        explicit Contrainte (Fenetre& f) : fenetre (f) {}

        void checkBounds (Rectangle<int>& b, const Rectangle<int>& avant, const Rectangle<int>& limites, bool haut, bool gauche, bool bas, bool droite) override
        {
            ComponentBoundsConstrainer::checkBounds (b, avant, limites, haut, gauche, bas, droite);
            if (! (haut || gauche || bas || droite))
                return;
            const auto cadre = fenetre.rack->tailleCadre();
            const auto t = fenetre.rack->tirer ({ b.getWidth() - cadre.getLeftAndRight(), b.getHeight() - cadre.getTopAndBottom() }, gauche || droite, haut || bas)
                         + Point<int> (cadre.getLeftAndRight(), cadre.getTopAndBottom());
            b = { gauche ? b.getRight() - t.x : b.getX(), haut ? b.getBottom() - t.y : b.getY(), t.x, t.y };
            if (const auto ecran = fenetre.rack->zoneEcran())
            {
                if (! haut)               b.setY (jmin (b.getY(), jmax (ecran->getY(), ecran->getBottom() - t.y)));
                if (! gauche && ! droite) b.setX (jmin (b.getX(), jmax (ecran->getX(), ecran->getRight() - t.x)));
            }
        }

        Fenetre& fenetre;
    };

    PropertiesFile& reglages;
    Rack* rack; // détenu par la fenêtre
    Contrainte contrainte { *this };
    bool pret = false, etaitAgrandie = false;
};

struct Application : JUCEApplication
{
    const String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override    { return false; }
    void anotherInstanceStarted (const String&) override { if (fenetre != nullptr) fenetre->toFront (true); }

    void initialise (const String&) override
    {
        LookAndFeel::setDefaultLookAndFeel (&style);
        PropertiesFile::Options o;
        o.applicationName = "Rack";
        o.filenameSuffix = "xml";
        o.folderName = "Rack";
        o.osxLibrarySubFolder = "Application Support";
        reglages = std::make_unique<PropertiesFile> (o);
        fenetre = std::make_unique<Fenetre> (*reglages);
    }

    void shutdown() override
    {
        fenetre.reset();
        reglages.reset();
        LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    Style style;
    std::unique_ptr<PropertiesFile> reglages;
    std::unique_ptr<Fenetre> fenetre;
};

START_JUCE_APPLICATION (Application)
