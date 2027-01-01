#include "../src/Plugins.h"
#include "../src/Presets.h"
#include "Mesure.h"
#include "StudioTests.h"
#include "../src/Accordeur.h"
#include "../src/Audio.h"
#include "../src/Cadrage.h"
#include "../src/Pedalier.h"
#include "../src/Sessions.h"
#include <iostream>
#if JUCE_LINUX
 #include <csignal>
 #include <sys/resource.h>
#endif

using namespace juce;
static int echecs = 0;
#define VERIFIE(cond) do { if (! (cond)) { std::cerr << "ECHEC ligne " << __LINE__ << " : " #cond "\n"; ++echecs; } } while (false)

static String chemin (const String& c) { return c.replaceCharacter ('/', File::getSeparatorChar()); }

static void testerPresets()
{
    const auto racine = File::getSpecialLocation (File::tempDirectory).getFullPathName();
    const Preset usine { File (racine + chemin ("/x/Archetype Nolly X/Artists/Bob/Clean Lead.xml")), "Archetype Nolly X", "Artists/Bob" },
                 perso { File (racine + chemin ("/x/Mantra/User/Zed.xml")), "Mantra", "User" };
    VERIFIE (correspond (usine, "nolly  lead") && correspond (usine, "bob") && correspond (usine, ""));
    VERIFIE (! correspond (usine, "nolly crunch"));
    const Preset alice { File (racine + chemin ("/x/Archetype Nolly X/Artists/Alice/Zoe.xml")), "Archetype Nolly X", "Artists/Alice" }, bob10 { File (racine + chemin ("/x/Archetype Nolly X/Artists/Bob/Clean 10.xml")), "Archetype Nolly X", "Artists/Bob" },
                 bob9 { File (racine + chemin ("/x/Archetype Nolly X/Artists/Bob/Clean 9.xml")), "Archetype Nolly X", "Artists/Bob" };
    const auto ordre = [&] (const Favoris& f)
    {
        std::vector<Preset> l { bob10, usine, perso, bob9, alice };
        trier (l.begin(), l.end(), f);
        StringArray noms;
        for (auto& p : l) noms.add (p.nom());
        return noms.joinIntoString (",");
    };
    VERIFIE (ordre ({}) == "Zed,Zoe,Clean 9,Clean 10,Clean Lead");
    VERIFIE (ordre ({ usine.cle() }) == "Clean Lead,Zed,Zoe,Clean 9,Clean 10");

    // Preset tel que stocké sur disque
    ValueTree preset ("nolly-x"), modele ("appModel"), sous ("subModels"), reverb ("reverb"), midi ("midiMap");
    modele.setProperty ("selectedAmp", "2", nullptr);
    reverb.setProperty ("reverbMix", "0.32", nullptr);
    ValueTree parametres ("parameters");
    parametres.setProperty ("inputGain", "0", nullptr);
    parametres.setProperty ("gateThreshold", "-60", nullptr);
    sous.appendChild (parametres, nullptr);
    midi.setProperty ("cc", "9", nullptr);
    sous.appendChild (reverb, nullptr);
    sous.appendChild (midi, nullptr);
    modele.appendChild (sous, nullptr);
    preset.appendChild (modele, nullptr);
    MemoryOutputStream fichier;
    preset.writeToStream (fichier);

    // État tel que rendu par l'hôte VST3 de JUCE, avec des données privées en fin de bloc
    MemoryBlock interne, hote;
    AudioProcessor::copyXmlToBinary (*parseXML ("<appModel selectedAmp='0' garde='oui'><subModels><reverb reverbMix='0' reverbDecay='5'/><midiMap cc='1'/><preset presetChanged='true'/><parameters inputLocked='true' gateLocked='false' inputGain='3' gateThreshold='-80'/></subModels></appModel>"), interne);
    interne.append ("PRIVE", 5);
    XmlElement etat ("VST3PluginState");
    etat.createNewChildElement ("IComponent")->addTextElement (interne.toBase64Encoding());
    AudioProcessor::copyXmlToBinary (etat, hote);

    const auto resultat = etatAvecPreset (hote, fichier.getMemoryBlock(), 42);
    VERIFIE (presetAffiche (hote).modifie && ! presetAffiche (resultat).modifie && ! presetAffiche ({}).modifie);
    VERIFIE (presetAffiche (resultat).uid == 42 && presetAffiche (hote).uid == 0);
    // Valeur relevée dans Archetype Nolly X pour ce fichier
    VERIFIE (String ("C:\\ProgramData\\Neural DSP\\Archetype Nolly X\\User\\Stress Relief.xml").hashCode64() == -7168423074715881611LL);
    MemoryBlock relu;
    const auto xmlHote = AudioProcessor::getXmlFromBinary (resultat.getData(), (int) resultat.getSize());
    VERIFIE (xmlHote != nullptr);
    if (xmlHote == nullptr)
        return;
    VERIFIE (relu.fromBase64Encoding (xmlHote->getChildByName ("IComponent")->getAllSubText()));
    VERIFIE (String::fromUTF8 ((const char*) relu.getData() + relu.getSize() - 5, 5) == "PRIVE");
    const auto xml = AudioProcessor::getXmlFromBinary (relu.getData(), (int) relu.getSize());
    auto* s = xml->getChildByName ("subModels");
    VERIFIE (xml->getStringAttribute ("selectedAmp") == "2" && xml->getStringAttribute ("garde") == "oui");
    VERIFIE (s->getChildByName ("reverb")->getStringAttribute ("reverbMix") == "0.32");
    VERIFIE (s->getChildByName ("reverb")->getStringAttribute ("reverbDecay") == "5");
    VERIFIE (s->getChildByName ("midiMap")->getStringAttribute ("cc") == "1");

    VERIFIE (s->getChildByName ("preset")->getStringAttribute ("presetChanged") == "false");
    VERIFIE (s->getChildByName ("parameters")->getStringAttribute ("inputGain") == "3");
    VERIFIE (s->getChildByName ("parameters")->getStringAttribute ("gateThreshold") == "-60");

    // Soldano et Fortin : l'attribut est sur la racine sans nœud preset
    XmlElement etat2 ("VST3PluginState");
    MemoryBlock interne2, hote2;
    AudioProcessor::copyXmlToBinary (*parseXML ("<appModel presetChanged='true' gain='7'><subModels/></appModel>"), interne2);
    etat2.createNewChildElement ("IComponent")->addTextElement (interne2.toBase64Encoding());
    AudioProcessor::copyXmlToBinary (etat2, hote2);
    VERIFIE (presetAffiche (hote2).modifie && ! presetAffiche (etatAvecPreset (hote2, fichier.getMemoryBlock(), 42)).modifie);
    VERIFIE (! presetAffiche (etatSansAsterisque (hote2)).modifie);

    VERIFIE (etatAvecPreset (hote, MemoryBlock ("n'importe quoi", 14), 42).isEmpty());
    VERIFIE (etatAvecPreset ({}, fichier.getMemoryBlock(), 42).isEmpty());
}

static void testerFiltres()
{
    const auto preset = [] (const char* type, const char* xml)
    {
        ValueTree racine (type);
        racine.appendChild (ValueTree::fromXml (xml), nullptr);
        MemoryOutputStream sortie;
        racine.writeToStream (sortie);
        return analyser (sortie.getMemoryBlock());
    };
    const auto a = preset ("nolly-x", "<appModel selectedAmp='1'><subModels><ampParameters sectionActive='true'/>"
                                      "<preFX sectionActive='false'><subModels><overdrive1 overdrive1Active='true'/></subModels></preFX>"
                                      "<postFX sectionActive='true'><subModels><reverb reverbActive='true'/><postDelay postDelayActive='false'/></subModels></postFX></subModels></appModel>");
    VERIFIE (a.ampli == "Crunch" && a.effets == StringArray ("Reverb"));
    const auto m = preset ("mayer", "<appModel selectedAmp='1'><eq dumbleCompressorActive='true' twoRockCompressorActive='true'/><ampParameters sectionActive='false'/></appModel>");
    VERIFIE (m.ampli.isEmpty() && m.effets == StringArray ("Compresseur"));
    VERIFIE (preset ("mantra", "<appModel/>").ampli.isEmpty() && preset ("nolly-x", "<appModel selectedAmp='9'/>").ampli.isEmpty());

    {   // Un preset n'est relu que si son fichier a changé
        const auto f = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("rack-preset", ".xml");
        const auto ecrire = [&] (const char* ampli)
        {
            ValueTree racine ("nolly-x");
            racine.appendChild (ValueTree::fromXml (String ("<appModel selectedAmp='") + ampli + "'><ampParameters/></appModel>"), nullptr);
            f.deleteFile();
            FileOutputStream sortie (f);
            racine.writeToStream (sortie);
        };
        ecrire ("1");
        const auto un = analyserSiChange (f, -1);
        VERIFIE (un && un->ampli == "Crunch" && ! analyserSiChange (f, un->date));
        ecrire ("3");
        f.setLastModificationTime (Time (un->date + 5000));
        const auto deux = analyserSiChange (f, un->date);
        VERIFIE (deux && deux->ampli == "Lead");
        f.deleteFile();
    }

    const Preset usine { File::getSpecialLocation (File::tempDirectory).getChildFile ("A.xml"), "Archetype Nolly X", "Artists/Bob" };
    Filtres f;
    VERIFIE (! f.actif() && f.accepte (usine, nullptr, {}));
    f.amplis.add ("Crunch"); f.amplis.add ("Lead"); f.effets.add ("Reverb");
    VERIFIE (f.actif() && f.accepte (usine, &a, {}) && ! f.accepte (usine, nullptr, {}));
    f.effets.add ("Delay");
    VERIFIE (! f.accepte (usine, &a, {}));
    f = {}; f.artiste = "Bob"; f.usine = true;
    VERIFIE (f.accepte (usine, nullptr, {}));
    f.favoris = true;
    VERIFIE (! f.accepte (usine, nullptr, {}) && f.accepte (usine, nullptr, { usine.cle() }));
    f = {}; f.miens = true;
    VERIFIE (! f.accepte (usine, nullptr, {}));
}

static bool proche (double a, double b, double e = 0.02) { return std::abs (a - b) < e; }

static void testerStudio()
{
    const auto silence = [] (int) { return 0.0f; };
    const auto un = [] (int) { return 1.0f; };

    {   // Boucle libre : longueur entre les deux appuis, lecture aussitôt, volume 0,8
        Banc b;
        auto* a = b.s.nouvelle ("A", {});
        VERIFIE (a != nullptr && b.s.nouvelle ("B", {}) == nullptr);
        b.jouer (200, un);
        b.s.terminer();
        b.jouer (100, silence);
        VERIFIE (a->etat == Boucle::joue && a->longueur == 2000 && b.s.longueurBase() == 2000);
        VERIFIE (proche (b.sortie[2900], 0.8));
        // muet, puis solo d'une autre
        a->muet = true;
        b.jouer (60, silence);
        VERIFIE (proche (b.sortie.back(), 0));
        a->muet = false;

        // Deuxième boucle : attend le tour, dure 1 ou 2 fois la première
        auto* c = b.s.nouvelle ("C", {});
        b.jouer (10, un);
        VERIFIE (c->etat == Boucle::attente);
        b.jouer (400, un);
        VERIFIE (c->etat == Boucle::enregistre);
        b.s.terminer();
        b.jouer (400, un);
        VERIFIE (c->longueur == 4000);
        c->solo = true;
        b.jouer (60, silence);
        VERIFIE (proche (b.sortie.back(), 0.8));
        c->solo = false;
        b.jouer (60, silence);
        VERIFIE (proche (b.sortie.back(), 1.6));

        // Couche puis annulation
        VERIFIE (b.s.peutSuperposer (*a) && ! b.s.peutAnnuler (*a));
        c->muet = true;
        b.s.superposer (*a);
        b.jouer (230, un);
        b.s.superposer (*a);
        b.jouer (260, silence);
        VERIFIE (a->etat == Boucle::joue && a->prises.size() == 2);
        VERIFIE (b.sortie.back() > 1.5f);
        b.s.annulerCouche (*a);
        b.jouer (60, silence);
        VERIFIE (proche (b.sortie.back(), 0.8));

        b.s.lireOuArreter();
        b.jouer (60, silence);
        VERIFIE (! b.s.joue() && proche (b.sortie.back(), 0));
        b.s.toutSupprimer();
        b.jouer (2, silence);
        VERIFIE (b.s.liste().empty() && b.s.longueurBase() == 0);
    }

    {   // Une longue boucle s'arrête au dernier tour entier avant 20 minutes, pas au double
        Banc b;
        b.s.preparer (100.0);
        b.s.ajouter (boucleSinus (20000, 40, 100), 20000, 0);
        b.s.lireOuArreter();
        b.jouer (1, silence);
        auto* a = b.s.nouvelle ("A", {});
        while (a->etat != Boucle::enregistre) b.jouer (1, silence);
        b.jouer (10800, silence);
        b.s.terminer();
        for (int i = 0; i < 2000 && a->etat != Boucle::joue; ++i) b.jouer (10, silence);
        VERIFIE (a->etat == Boucle::joue && a->longueur == 120000);
    }

    {   // Latence compensée : un son joué « latence » après le début se retrouve au début de la boucle
        Banc b;
        b.s.fixerLatence (30);
        auto* a = b.s.nouvelle ("A", {});
        b.jouer (100, [] (int i) { return i == 530 ? 1.0f : 0.0f; });
        b.s.terminer();
        b.jouer (100, silence);
        VERIFIE (a->longueur == 1000 && proche (a->prises[0]->a (500)[0], 1.0) && proche (b.sortie[1500], 0.8));
    }

    {   // Vitesse et inversion
        Banc b;
        auto* a = b.s.nouvelle ("A", {});
        b.jouer (100, [] (int i) { return i >= 300 ? (float) i / 1000.0f : 0.0f; });
        b.s.terminer();
        b.jouer (50, silence);
        a->volume = 1.0f;
        a->vitesse = 0.5f;
        b.jouer (100, silence); // horloge 2500 : (2499 * 0,5) mod 1000 = 249,5
        VERIFIE (proche (b.sortie[1000 + 700], 0.85) || proche (b.sortie[2400], 0.2, 0.25));
        a->vitesse = 1.0f;
        a->inverse = true;
        b.jouer (50, silence);
        const auto k = 2700 % 1000; // position directe
        VERIFIE (proche (b.sortie[2700], (999 - k) >= 300 ? (999 - k) / 1000.0 : 0.0));
        VERIFIE (! b.s.peutSuperposer (*a));
    }

    {   // Métronome : la première boucle dure un nombre entier de mesures, après une mesure de décompte
        Banc b;
        b.s.metronome.bpm = 120; // 500 échantillons par temps, 2000 par mesure
        b.s.metronome.actif = true;
        b.s.metronome.volume = 0;
        b.jouer (30, un);
        auto* a = b.s.nouvelle ("A", {});
        b.jouer (200, un);
        VERIFIE (a->etat == Boucle::attente);
        b.jouer (400, un);
        VERIFIE (a->etat == Boucle::enregistre);
        b.s.terminer();
        b.jouer (500, un);
        VERIFIE (a->longueur > 0 && a->longueur % 2000 == 0);
        VERIFIE (b.s.position().getBpm().hasValue() && *b.s.position().getBpm() == 120.0);
    }

    for (auto decompte : { true, false })
    {   // Fil audio en marche : la première boucle attend la mesure, même si des blocs passent avant la commande
        BancVivant b;
        b.s.metronome.actif = true;
        b.s.metronome.volume = 0;
        b.s.metronome.decompte = decompte;
        b.attendre (100); // une mesure dure 750 blocs à 120 à la noire
        auto* a = b.s.nouvelle ("A", {});
        b.attendre (60);
        VERIFIE (a->etat == Boucle::attente);
        b.attendre (decompte ? 1450 : 700);
        VERIFIE (a->etat == Boucle::enregistre);
        b.arreter();
    }

    {   // Mesures composées : 7/8 (2+3+2) a trois débuts de groupe, et un temps muet ne sonne pas
        Studio::Metronome m;
        VERIFIE (Studio::mesures().size() == 21 && Studio::nomMesure (19) == "7/8 (2+3+2)" && Studio::nomMesure (2) == "4/4");
        m.choisirMesure (19);
        VERIFIE (m.temps == 7 && m.division == 8 && m.etats[0] == Studio::fort && m.etats[1] == Studio::faible && m.etats[2] == Studio::fort && m.etats[5] == Studio::fort && m.etats[6] == Studio::faible);
        for (int son = 0; son < 6; ++son)
        {
            Banc b;
            b.s.preparer (8000.0);
            b.s.metronome.son = son;
            b.s.metronome.actif = true;
            b.jouer (20, silence, 100);
            VERIFIE (*std::max_element (b.sortie.begin(), b.sortie.end()) > 0.05f && *std::max_element (b.sortie.begin(), b.sortie.end()) <= 1.0f);
            for (auto& e : b.s.metronome.etats) e = Studio::silence;
            b.jouer (40, silence, 100);
            b.sortie.clear();
            b.jouer (80, silence, 100);
            VERIFIE (proche (*std::max_element (b.sortie.begin(), b.sortie.end()), 0, 1e-6));
        }
    }

    {   // Enregistrement : deux fichiers, sans le clic
        Banc b;
        b.s.metronome.actif = true;
        const auto dossier = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("rack-test", {});
        VERIFIE (b.s.commencerEnregistrement (dossier.getChildFile ("f.wav"), dossier.getChildFile ("b.wav")).isEmpty());
        b.jouer (100, [] (int) { return 0.5f; });
        b.s.arreterEnregistrement();
        AudioFormatManager formats;
        formats.registerFormat (new WavAudioFormat(), true);
        for (auto* nom : { "f.wav", "b.wav" })
        {
            std::unique_ptr<AudioFormatReader> r (formats.createReaderFor (dossier.getChildFile (nom)));
            VERIFIE (r != nullptr && r->lengthInSamples == 1000 && r->bitsPerSample == 24);
            if (r == nullptr) continue;
            AudioBuffer<float> t (2, 1000);
            r->read (&t, 0, 1000, 0, true, true);
            VERIFIE (proche (t.getMagnitude (0, 1000), 0.5, 0.001));
        }
        // En cours de prise, l'en-tête annonce déjà le son écrit : un plantage laisse un fichier lisible
        VERIFIE (b.s.commencerEnregistrement (dossier.getChildFile ("p.wav"), dossier.getChildFile ("q.wav")).isEmpty());
        b.jouer (100, [] (int) { return 0.5f; }, 128);
        int64 lisibles = 0;
        for (int i = 0; i < 300 && lisibles < 5000; ++i)
        {
            Thread::sleep (10);
            std::unique_ptr<AudioFormatReader> r (formats.createReaderFor (dossier.getChildFile ("p.wav")));
            lisibles = r != nullptr ? r->lengthInSamples : 0;
        }
        VERIFIE (lisibles >= 5000 && b.s.arreterEnregistrement());
       #if JUCE_LINUX
        {   // Disque plein : signalé
            const auto ancien = std::signal (SIGXFSZ, SIG_IGN);
            rlimit avant {}, plein {};
            getrlimit (RLIMIT_FSIZE, &avant);
            plein = avant;
            plein.rlim_cur = 20000;
            setrlimit (RLIMIT_FSIZE, &plein);
            VERIFIE (b.s.commencerEnregistrement (dossier.getChildFile ("r.wav"), dossier.getChildFile ("s.wav")).isEmpty() && ! b.s.ecritureEnEchec());
            b.jouer (100, [] (int) { return 0.5f; }, 128);
            VERIFIE (! b.s.arreterEnregistrement());
            setrlimit (RLIMIT_FSIZE, &avant);
            std::signal (SIGXFSZ, ancien);
        }
       #endif
        // Une prise s'arrête si la carte son change de fréquence
        VERIFIE (b.s.commencerEnregistrement (dossier.getChildFile ("g.wav"), dossier.getChildFile ("h.wav")).isEmpty());
        b.s.preparer (1000.0);
        VERIFIE (b.s.enregistrementEnCours());
        b.s.preparer (2000.0);
        VERIFIE (! b.s.enregistrementEnCours());
        VERIFIE (sessions::nomWav (dossier.getChildFile ("f.wav")) == dossier.getChildFile ("f.wav") && sessions::nomWav (dossier.getChildFile ("v1.2")) == dossier.getChildFile ("v1.2.wav")
                 && ! sessions::nomWav (dossier.getChildFile ("f")).exists());
        // Un fichier existant n'est jamais écrasé
        VERIFIE (b.s.commencerEnregistrement (dossier.getChildFile ("f.wav"), dossier.getChildFile ("c.wav")).isNotEmpty());
        dossier.deleteRecursively();
    }
}

// Le plugin remplit sa place, sauf si l'écran ou la taille minimale l'empêchent.
static void testerCadrage()
{
    const Cadrage brut { { 940, 540 }, { 2000, 1000 }, 970.0 / 741.0, 300, 132 };
    const auto c = brut.caler();
    const auto bande = [] (const Cadrage& k, Point<int> t) { return (t.x - k.cote) - k.pluginPour (t.y) * k.ratio; };
    for (auto [l, h] : { std::pair { true, false }, std::pair { false, true }, std::pair { true, true } })
        for (int x = 700; x < 1400; x += 37)
            for (int y = 400; y < 950; y += 41)
            {
                const auto t = c.tirer ({ x, y }, l, h);
                VERIFIE (std::abs (bande (c, t)) <= 1.4 && t.x >= 940 && t.y >= 621 && t.y <= 1000);
            }
    VERIFIE (c.tirer ({ 1270, 600 }, true, false) == Point<int> (1270, 873) && c.tirer ({ 900, 873 }, false, true) == Point<int> (1270, 873));
    VERIFIE (c.tirer ({ 1800, 900 }, true, false) == Point<int> (1800, 1000)); // plus de place en hauteur : seules les bandes grandissent
    VERIFIE (c.epouser (741) == Point<int> (1270, 873));
    VERIFIE (c.epouser (3000).y == 1000 && std::abs (bande (c, c.epouser (3000))) <= 1.4);
    VERIFIE (std::abs (bande (c, c.epouser (100))) <= 1.4 && c.epouser (100).x == 940);

    // Studio : il cède ses boucles avant que le plugin ne soit trop petit pour la largeur
    auto s = brut;
    s.barre = 52; s.complet = 352;
    s = s.caler();
    VERIFIE (s.minimum.y == 673 && s.pluginPour (984) == 500 && s.pluginPour (700) == 489 && s.pluginPour (673) == 489);
    VERIFIE (s.epouser (741) == Point<int> (300 + roundToInt (516 * s.ratio), 1000));
    VERIFIE (s.tirer ({ 1200, 700 }, false, true).y == 700);
    s.complet = 900; // plus haut que l'écran
    VERIFIE (s.epouser (741).y == 1000 && s.epouser (741).x == 940);

    // Écran plus petit que le minimum
    const Cadrage petit { { 940, 540 }, { 800, 500 }, 970.0 / 741.0, 300, 132 };
    VERIFIE (petit.caler().minimum == petit.minimum);
    VERIFIE (petit.epouser (741) == Point<int> (940, 540) && petit.tirer ({ 1200, 700 }, true, true).y == 540);
}

static void testerAccordeur()
{
    const auto corde = [] (double f, double hz, float volume = 0.2f)
    {
        std::vector<float> x ((size_t) accordeur::taille (hz));
        Random hasard (1);
        for (size_t i = 0; i < x.size(); ++i) // l'harmonique 2 domine souvent sur une corde grave
            for (auto [rang, force] : { std::pair { 1, 0.5 }, std::pair { 2, 1.0 }, std::pair { 3, 0.5 }, std::pair { 5, 0.2 } })
                x[i] += volume * (float) (force * std::sin (MathConstants<double>::twoPi * f * rang * (double) i / hz + rang)) + volume * 0.01f * (hasard.nextFloat() - 0.5f);
        return x;
    };
    for (auto hz : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (auto& a : accordeur::accordages())
            for (auto c : a.cordes)
                for (auto decalage : { -20.0, 0.0, 7.0 })
                {
                    const auto e = accordeur::viser (accordeur::frequence (corde (440.0 * std::pow (2.0, (c - 69 + decalage / 100.0) / 12.0), hz), hz), a.cordes, 440.0);
                    VERIFIE (e.note == c && std::abs (e.cents - decalage) < 1.0);
                }
    VERIFIE (juce::exactlyEqual (accordeur::frequence (corde (110, 48000, 0.0f), 48000), 0.0));
    VERIFIE (juce::exactlyEqual (accordeur::frequence ({}, 48000), 0.0));
    auto bruit = corde (110, 48000, 0.0f);
    Random hasard (2);
    for (auto& v : bruit) v = hasard.nextFloat() - 0.5f;
    VERIFIE (juce::exactlyEqual (accordeur::frequence (bruit, 48000), 0.0));
    VERIFIE (accordeur::viser (432.0, {}, 432.0).note == 69 && accordeur::nom (40) == "E2");
    VERIFIE (proche (accordeur::frequenceDe (40, 440.0), 82.407, 0.001) && proche (accordeur::frequenceDe (69, 432.0), 432.0, 1e-9));
    VERIFIE (accordeur::viser (73.42, { 40, 45 }, 440.0).note == 40); // corde très détendue : vise toujours la sienne
}

// L'accordeur reçoit la guitare et coupe le son du plugin, sans claquement.
static void testerCoupure()
{
    struct Direct : AudioProcessorGraph {} graphe; // relie l'entrée à la sortie
    using Noeud = AudioProcessorGraph::AudioGraphIOProcessor;
    graphe.setPlayConfigDetails (1, 1, 48000, 64);
    const auto e = graphe.addNode (std::make_unique<Noeud> (Noeud::audioInputNode)), s = graphe.addNode (std::make_unique<Noeud> (Noeud::audioOutputNode));
    graphe.addConnection ({ { e->nodeID, 0 }, { s->nodeID, 0 } });

    struct Carte : AudioIODevice
    {
        Carte() : AudioIODevice ("", "") {}
        StringArray getOutputChannelNames() override { return { "1" }; }
        StringArray getInputChannelNames() override { return { "1" }; }
        Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
        Array<int> getAvailableBufferSizes() override { return { 64 }; }
        int getDefaultBufferSize() override { return 64; }
        String open (const BigInteger&, const BigInteger&, double, int) override { return {}; }
        void close() override {}
        bool isOpen() override { return true; }
        void start (AudioIODeviceCallback*) override {}
        void stop() override {}
        bool isPlaying() override { return true; }
        String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return 64; }
        double getCurrentSampleRate() override { return 48000; }
        int getCurrentBitDepth() override { return 24; }
        BigInteger getActiveOutputChannels() const override { return 1; }
        BigInteger getActiveInputChannels() const override { return 1; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
    } carte;
    AudioProcessorPlayer lecteur;
    Studio studio;
    SortieAudio sortie (lecteur, studio);
    sortie.audioDeviceAboutToStart (&carte);
    lecteur.setProcessor (&graphe);
    const std::vector<float> entree (64, 0.5f);
    std::vector<float> sons (64);
    const auto jouer = [&]
    {
        const float* in[] { entree.data() };
        float* out[] { sons.data() };
        sortie.audioDeviceIOCallbackWithContext (in, 1, out, 1, 64, {});
    };
    float lus[256];
    for (int i = 0; i < 4; ++i) jouer();
    VERIFIE (proche (sons[0], 0.5, 1e-6) && proche (sons[63], 0.5, 1e-6) && sortie.lireGuitare (lus, 256) == 0);
    sortie.accorder (true);
    jouer();
    VERIFIE (sons[0] > 0.45f && proche (sons[63], 0, 1e-6));
    jouer();
    VERIFIE (proche (sons[0], 0, 1e-6) && sortie.lireGuitare (lus, 256) == 128 && proche (lus[127], 0.5, 1e-6));
    sortie.accorder (false);
    jouer();
    VERIFIE (sons[0] < 0.05f && proche (sons[63], 0.5, 1e-6));
    jouer();
    VERIFIE (proche (sons[0], 0.5, 1e-6));
    sortie.audioDeviceStopped();
    lecteur.setProcessor (nullptr);
}

static void testerSessions()
{
    const auto dossier = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("rack-session", {});
    dossier.createDirectory();
    Banc b;
    auto* a = b.s.nouvelle ("Rythme", "Nolly");
    b.jouer (100, [] (int i) { return i < 500 ? 0.5f : 0.0f; });
    b.s.terminer();
    b.jouer (60, [] (int) { return 0.0f; });
    a->volume = 0.6f;
    a->inverse = true;
    b.s.metronome.bpm = 97;
    VERIFIE (sessions::sauver (b.s, dossier.getChildFile ("S"), "Archetype Nolly X", MemoryBlock ("etat", 4)));
    VERIFIE (sessions::sauver (b.s, dossier.getChildFile ("S"), "Archetype Nolly X", MemoryBlock ("etat", 4))); // remplacement
    VERIFIE (dossier.getNumberOfChildFiles (File::findDirectories) == 1);
    // Un fichier rangé là par l'utilisateur survit au remplacement, même coupé en route
    dossier.getChildFile ("S/export.wav").replaceWithText ("x");
    dossier.getChildFile ("S.ancien/notes.txt").create();
    VERIFIE (sessions::sauver (b.s, dossier.getChildFile ("S"), "Archetype Nolly X", MemoryBlock ("etat", 4)));
    VERIFIE (dossier.getChildFile ("S/export.wav").loadFileAsString() == "x" && dossier.getChildFile ("S/notes.txt").exists());
    VERIFIE (dossier.getNumberOfChildFiles (File::findDirectories) == 1 && dossier.getChildFile ("S").getNumberOfChildFiles (File::findFiles) == 5);

    Banc c; // même fréquence
    const auto lu = sessions::charger (c.s, dossier.getChildFile ("S"));
    VERIFIE (lu.erreur.isEmpty() && lu.plugin == "Archetype Nolly X" && lu.etatPlugin.getSize() == 4);
    VERIFIE (c.s.liste().size() == 1 && c.s.longueurBase() == 1000 && c.s.metronome.bpm == 97.0);
    if (c.s.liste().size() == 1)
    {
        auto& r = *c.s.liste()[0];
        VERIFIE (r.nom == "Rythme" && r.inverse && proche (r.volume, 0.6) && proche (r.prises[0]->a (400)[0], 0.5) && proche (r.prises[0]->a (700)[0], 0));
        const auto rendu = sessions::rendre (r);
        VERIFIE (proche (rendu.getSample (0, 100), 0) && proche (rendu.getSample (0, 700), 0.3));
        VERIFIE (sessions::rendreMix (c.s).getNumSamples() == 1000);
    }

    Banc d; // carte son réglée sur une autre fréquence : durée gardée
    d.s.preparer (2000.0);
    VERIFIE (sessions::charger (d.s, dossier.getChildFile ("S")).erreur.isEmpty() && d.s.longueurBase() == 2000);
    if (! d.s.liste().empty())
        VERIFIE (proche (d.s.liste()[0]->prises[0]->a (800)[0], 0.5) && proche (d.s.liste()[0]->prises[0]->a (1500)[0], 0));

    {   // Import : le premier WAV fixe la base, le suivant est complété jusqu'au tour suivant
        AudioBuffer<float> son (1, 1500);
        for (int i = 0; i < 1500; ++i) son.setSample (0, i, 0.5f);
        const auto wav = dossier.getChildFile ("Accompagnement.wav");
        VERIFIE (sessions::ecrireWav (wav, son, 2000.0, 24));
        Banc i;
        VERIFIE (sessions::importer (i.s, wav).isEmpty() && i.s.longueurBase() == 750 && i.s.liste()[0]->nom == "Accompagnement");
        VERIFIE (sessions::importer (c.s, wav).isEmpty() && c.s.liste().size() == 2 && c.s.longueurBase() == 1000 && c.s.liste()[1]->longueur == 1000);
        auto& p = *c.s.liste()[1]->prises[0];
        VERIFIE (proche (p.a (700)[1], 0.5) && proche (p.a (800)[0], 0));
        VERIFIE (sessions::importer (c.s, dossier.getChildFile ("S/session.xml")).isNotEmpty() && c.s.liste().size() == 2);
        c.s.supprimer (*c.s.liste()[1]);
    }

    // Session abîmée : les boucles présentes restent
    dossier.getChildFile ("S/boucle-1-couche-1.wav").deleteFile();
    VERIFIE (sessions::charger (c.s, dossier.getChildFile ("S")).erreur.isNotEmpty() && c.s.liste().size() == 1);
    dossier.deleteRecursively();

    VERIFIE (Pedalier::cle (MidiMessage::controllerEvent (1, 64, 127)) == 64 && Pedalier::cle (MidiMessage::controllerEvent (1, 64, 0)) == -1);
    VERIFIE (Pedalier::cle (MidiMessage::programChange (3, 5)) == ((2 << 16) | (2 << 8) | 5) && Pedalier::cle (MidiMessage::noteOff (1, 60)) == -1);
}

// Une pédale commande une action ou un preset, jamais les deux, et s'en souvient.
static void testerPedalier()
{
    PropertiesFile reglages (File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("rack-pedalier", ".xml"), {});
    String rappele;
    int action = -1;
    Pedalier p (reglages);
    p.surPreset = [&] (const String& c) { rappele = c; };
    p.surAction = [&] (int a) { action = a; };
    p.apprendrePreset ("Mantra/User/Mon son");
    VERIFIE (p.apprend ("Mantra/User/Mon son") && ! p.apprend ("autre"));
    p.recevoir (5);
    VERIFIE (rappele.isEmpty() && ! p.apprend ("Mantra/User/Mon son") && p.decrirePreset ("Mantra/User/Mon son") == "CC 5, canal 1");
    p.recevoir (5);
    VERIFIE (rappele == "Mantra/User/Mon son" && action == -1);
    p.apprendrePreset ("Mantra/User/Mon son"); // change de pédale
    p.recevoir (6);
    VERIFIE (p.decrirePreset ("Mantra/User/Mon son") == "CC 6, canal 1");
    rappele = {};
    Pedalier relu (reglages);
    relu.surPreset = p.surPreset;
    relu.recevoir (5);
    VERIFIE (rappele.isEmpty());
    relu.recevoir (6);
    VERIFIE (rappele == "Mantra/User/Mon son");
    p.apprendre (Pedalier::accordeur); // la pédale quitte le preset
    p.recevoir (6);
    rappele = {};
    p.recevoir (6);
    VERIFIE (rappele.isEmpty() && action == Pedalier::accordeur);
    reglages.getFile().deleteFile();
}

static File dossierTemporaire()
{
    const auto d = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("rack-defauts", {});
    d.createDirectory();
    return d;
}

// Charger une session par-dessus une autre, moteur en marche : la base ne doit jamais retomber à zéro.
static void testerBase()
{
    const auto dossier = dossierTemporaire();
    const auto s = dossier.getChildFile ("S"), xml = s.getChildFile ("session.xml");
    BancVivant b;
    b.s.ajouter (boucleSinus (4800, 40, 48000), 4800, 0);
    b.s.ajouter (boucleSinus (9600, 80, 48000), 4800, 0);
    VERIFIE (sessions::sauver (b.s, s, {}, {}));
    b.s.supprimer (*b.s.liste()[1]);
    VERIFIE (sessions::sauver (b.s, dossier.getChildFile ("Une"), {}, {}));
    for (int i = 0; i < 20; ++i)
    {
        VERIFIE (sessions::charger (b.s, dossier.getChildFile ("Une")).erreur.isEmpty());
        b.attendre (3);
        VERIFIE (b.s.longueurBase() == 4800);
    }
    b.arreter();

    // Session écrite avec une base nulle : retrouvée d'après la plus courte boucle.
    VERIFIE (xml.replaceWithText (xml.loadFileAsString().replace ("base=\"4800\"", "base=\"0\"")));
    Banc c;
    c.s.preparer (48000.0);
    VERIFIE (sessions::charger (c.s, s).erreur.isEmpty() && c.s.longueurBase() == 4800 && c.s.liste().size() == 2 && c.s.liste()[1]->longueur == 9600);

    // Valeurs abîmées : refusées, ou remplacées par défaut, sans planter.
    const auto original = xml.loadFileAsString();
    for (auto [avant, apres] : { std::pair { "base=\"0\"", "base=\"3000000000\"" }, { "base=\"0\"", "base=\"9000000000000000\"" }, { "frequence=\"48000.0\"", "frequence=\"nan\"" }, { "frequence=\"48000.0\"", "frequence=\"1e12\"" } })
    {
        VERIFIE (original.contains (avant) && xml.replaceWithText (original.replace (avant, apres)));
        VERIFIE (sessions::charger (c.s, s).erreur.isNotEmpty() && c.s.liste().size() == 2);
    }
    VERIFIE (xml.replaceWithText (original.replace ("bpm=\"120.0\"", "bpm=\"nan\"").replace ("volume=\"1.0\"", "volume=\"nan\"")));
    VERIFIE (sessions::charger (c.s, s).erreur.isEmpty() && c.s.metronome.bpm == 120.0 && proche (c.s.liste()[0]->volume, 0.8));
    VERIFIE (xml.replaceWithText (original));

    // Une première prise en cours n'a pas de base : la session déjà sur le disque reste.
    Banc d;
    d.s.nouvelle ("A", {});
    d.jouer (10, [] (int) { return 0.5f; });
    VERIFIE (! sessions::sauver (d.s, s, {}, {}) && xml.existsAsFile());

    // Une reprise illisible est rangée à côté, pas remplacée.
    const auto cote = sessions::mettreDeCote (s);
    VERIFIE (cote != s && ! s.exists() && cote.getChildFile ("session.xml").existsAsFile());
    dossier.deleteRecursively();
}

// La carte son change de fréquence juste après la première boucle : même durée, donc deux fois plus d'échantillons.
static void testerFrequence()
{
    const auto dossier = dossierTemporaire();
    Banc b;
    auto* a = b.s.nouvelle ("A", {});
    b.jouer (100, [] (int i) { return i < 500 ? 0.5f : 0.0f; });
    b.s.terminer();
    b.jouer (60, [] (int) { return 0.0f; });
    VERIFIE (a->longueur == 1000 && ! sessions::aConvertir (b.s));
    b.s.preparer (2000.0);
    VERIFIE (sessions::aConvertir (b.s));
    sessions::suivreFrequence (b.s, dossier.getChildFile ("conversion"));
    VERIFIE (! sessions::aConvertir (b.s) && b.s.longueurBase() == 2000 && b.s.liste().size() == 1);
    if (! b.s.liste().empty())
        VERIFIE (proche (b.s.liste()[0]->prises[0]->a (800)[0], 0.5) && proche (b.s.liste()[0]->prises[0]->a (1500)[0], 0));
    dossier.deleteRecursively();
}

// Un sinus converti reste le même sinus, sans décalage ni trou au raccord.
static void testerConversion()
{
    for (auto [avant, apres] : { std::pair { 48000, 44100 }, { 44100, 48000 }, { 48000, 96000 }, { 48000, 24000 }, { 5, 10 } })
    {
        const auto cycles = avant > 100 ? 440 : 0;
        AudioBuffer<float> t (2, avant);
        for (int i = 0; i < avant; ++i)
            for (int c = 0; c < 2; ++c)
                t.setSample (c, i, 0.5f * (float) std::cos (MathConstants<double>::twoPi * cycles * i / avant));
        const auto r = sessions::convertir (t, apres);
        double ecart = 0;
        for (int i = 0; i < apres; ++i)
            ecart = jmax (ecart, std::abs (r.getSample (1, i) - 0.5 * std::cos (MathConstants<double>::twoPi * cycles * i / apres)));
        VERIFIE (r.getNumSamples() == apres && ecart < 0.001);
    }
}

// Une boucle de sinus passe d'un réglage à l'autre sans jamais sauter d'un échantillon au suivant.
static constexpr float penteSinus = 0.5f * MathConstants<float>::twoPi * 40 / 4800;

static void testerVitesse()
{
    BancVivant b;
    auto* a = b.s.ajouter (boucleSinus (4800, 40, 48000), 4800, 0);
    b.s.lireOuArreter();
    b.attendre (60);
    for (int i = 0; i < 12; ++i)
    {
        a->vitesse = i % 3 == 0 ? 0.5f : i % 3 == 1 ? 2.0f : 1.0f;
        a->inverse = i % 2 == 0;
        b.attendre (41 + 7 * i);
    }
    b.arreter();
    VERIFIE (b.saut() < penteSinus * 2 * 1.1f); // vitesse double, pente double
    VERIFIE (*std::max_element (b.sortie.end() - 4800, b.sortie.end()) > 0.49f);
}

// Commencer une couche, la finir et l'annuler : la boucle ne s'interrompt pas et la couche s'éteint en douceur.
static void testerCouche()
{
    BancVivant b;
    auto* a = b.s.ajouter (boucleSinus (4800, 40, 48000), 4800, 0);
    b.s.lireOuArreter();
    b.attendre (60);
    b.guitare = true;
    b.attendre (500);
    for (int i = 0; i < 5; ++i)
    {
        b.s.superposer (*a);
        b.attendre (45 + i); // un peu plus d'un tour
        VERIFIE (a->etat == Boucle::superpose && a->prises.size() == 2);
        b.s.superposer (*a);
        b.attendre (10 + i);
        b.s.annulerCouche (*a);
        b.attendre (10);
        VERIFIE (a->etat == Boucle::joue && a->prises.size() == 1);
    }
    b.arreter();
    VERIFIE (b.saut() < penteSinus * 2.5f * 1.1f); // la boucle, la guitare et une couche de deux passages
}

// Supprimer une boucle qui joue : elle s'éteint, et l'autre continue.
static void testerSuppression()
{
    BancVivant b;
    b.s.ajouter (boucleSinus (4800, 40, 48000), 4800, 0);
    b.s.lireOuArreter();
    for (int i = 0; i < 5; ++i)
    {
        auto* c = b.s.ajouter (boucleSinus (4800, 40, 48000), 4800, 0);
        b.attendre (20 + 3 * i);
        b.s.supprimer (*c);
    }
    b.attendre (10);
    b.s.toutSupprimer();
    b.attendre (3);
    b.arreter();
    VERIFIE (b.saut() < penteSinus * 2 * 1.1f && b.sortie.back() == 0.0f);
}

// Deux couches à la fois, sur deux boucles : arrêter l'une n'arrête pas l'autre.
static void testerDeuxCouches()
{
    for (auto premiere : { true, false })
    {
        Banc b;
        auto* x = b.s.ajouter (boucleSinus (1000, 10, 1000), 1000, 0);
        auto* y = b.s.ajouter (boucleSinus (1000, 10, 1000), 1000, 0);
        const auto silence = [] (int) { return 0.0f; };
        b.s.lireOuArreter();
        b.jouer (10, silence);
        b.s.superposer (*x);
        b.s.superposer (*y);
        b.jouer (40, silence);
        b.s.superposer (premiere ? *x : *y);
        b.jouer (60, silence);
        VERIFIE (x->etat == (premiere ? Boucle::joue : Boucle::superpose) && y->etat == (premiere ? Boucle::superpose : Boucle::joue));
    }
}

// La liste n'est à relire que si un dossier a changé ; l'ordre se fait en deux temps, comme dans Panneau.
static void testerListe()
{
    const auto racine = dossierTemporaire();
    const auto creer = [&] (const char* c) { const auto f = racine.getChildFile (chemin (c)); f.getParentDirectory().createDirectory(); f.replaceWithText ("x"); return f; };
    creer ("Mantra/Zed.xml");
    creer ("Mantra/Artists/Bob/Lead.xml");
    creer ("Mantra/Artists/Bob/Note.txt");
    creer ("Mantra/User/Mien.xml");
    DatesDossiers dossiers;
    const StringArray plugins { "Mantra", "Absent" };
    auto tous = listerPresets (racine, plugins, dossiers);
    VERIFIE (tous.size() == 3 && dossiers.size() == 5 && inchanges (dossiers));
    for (auto& p : tous)
        VERIFIE (p.uid == p.fichier.hashCode64() && (p.nom() != "Lead" || p.dossier == "Artists/Bob"));
    Thread::sleep (1100); // JUCE lit les dates à la seconde près sous Linux, à la milliseconde sous Windows
    creer ("Mantra/User/Autre.xml");
    VERIFIE (! inchanges (dossiers));
    VERIFIE (listerPresets (racine, plugins, dossiers).size() == 4 && inchanges (dossiers));
    creer ("Absent/Neuf.xml");
    VERIFIE (! inchanges (dossiers));
    racine.deleteRecursively();
}

int main (int nombre, char** arguments)
{
    if (nombre > 1 && String (arguments[1]) == "--mesure")
    {
        mesurerInterface();
        mesurerMoteur();
        return 0;
    }
    testerBase();
    testerFrequence();
    testerConversion();
    testerVitesse();
    testerCouche();
    testerDeuxCouches();
    testerSuppression();
    testerSessions();
    testerPedalier();
    testerCadrage();
    testerAccordeur();
    testerCoupure();
    testerStudio();
    testerFiltres();
    testerListe();
    testerPresets();

    VERIFIE (estCandidat (chemin ("/vst3/Archetype Nolly X.vst3")));
    VERIFIE (! estCandidat (chemin ("/Archetype/Autre.vst3")));
    VERIFIE (estCandidat (chemin ("/VST3/Neural DSP/Mantra.vst3")));
    VERIFIE (! estCandidat (chemin ("/VST3/TONE3000.vst3")));
    VERIFIE (nomCourt ("Archetype: Tim Henson X") == "Tim Henson");
    VERIFIE (nomCourt ("Mantra") == "Mantra");
    VERIFIE (nomCourt ("Archetype") == "Archetype");

    juce::PluginDescription a, b;
    a.name = "Archetype: Nolly X"; a.uniqueId = 1; a.manufacturerName = "Neural DSP";
    b = a; b.uniqueId = 2;
    const auto dossier = juce::File::getSpecialLocation (juce::File::tempDirectory);
    VERIFIE (estNeuralDsp (a));
    VERIFIE (fichierEtat (dossier, a) != fichierEtat (dossier, b));
    VERIFIE (! fichierEtat (dossier, a).getFileName().containsChar (':'));
    return echecs;
}
