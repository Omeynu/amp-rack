#pragma once
#include "Studio.h"

// Sessions : un dossier avec session.xml et un WAV flottant par couche.
namespace sessions
{
    inline juce::AudioBuffer<float> lire (const Prise& p, juce::int64 longueur)
    {
        juce::AudioBuffer<float> t (2, (int) longueur);
        t.clear();
        for (int i = 0; i < t.getNumSamples() && i < p.capacite(); ++i)
        {
            t.setSample (0, i, p.a (i)[0]);
            t.setSample (1, i, p.a (i)[1]);
        }
        return t;
    }

    inline std::shared_ptr<Prise> versPrise (const juce::AudioBuffer<float>& t, int tailleBloc)
    {
        auto p = std::make_shared<Prise> (tailleBloc);
        p->reserver (t.getNumSamples() + 1);
        for (int i = 0; i < t.getNumSamples() && i < p->capacite(); ++i)
        {
            p->a (i)[0] = t.getSample (0, i);
            p->a (i)[1] = t.getSample (t.getNumChannels() > 1 ? 1 : 0, i);
        }
        return p;
    }

    // Change la longueur d'une boucle, prise en rond : sa fin se raccorde à son début.
    inline juce::AudioBuffer<float> convertir (const juce::AudioBuffer<float>& t, int longueur)
    {
        const auto n = t.getNumSamples();
        if (n == longueur || n == 0)
            return t;
        // L'interpolateur rend le son avec « retard » échantillons de décalage et part d'une mémoire vide :
        // on lui donne la boucle en avance d'autant, et on le lance sur quelques échantillons jetés.
        constexpr int retard = (int) juce::LagrangeInterpolator::getBaseLatency(), elan = 8;
        juce::AudioBuffer<float> source (1, elan + n + 16), r (t.getNumChannels(), longueur);
        for (int c = 0; c < t.getNumChannels(); ++c)
        {
            for (int i = 0; i < source.getNumSamples(); ++i)
                source.setSample (0, i, t.getSample (c, (int) ((i + retard + (juce::int64) elan * (n - 1)) % n))); // elan * n garde l'indice positif
            juce::LagrangeInterpolator interpolateur;
            float jetes[elan];
            interpolateur.process (1.0, source.getReadPointer (0), jetes, elan);
            interpolateur.process ((double) n / longueur, source.getReadPointer (0, elan), r.getWritePointer (c), longueur);
        }
        return r;
    }

    // « solo v1.2 » devient « solo v1.2.wav », et non « solo v1.wav », sans écraser un fichier que l'on n'a pas désigné.
    inline juce::File nomWav (const juce::File& f)
    {
        return f.hasFileExtension ("wav") ? f : f.getSiblingFile (f.getFileName() + ".wav").getNonexistentSibling();
    }

    inline bool ecrireWav (const juce::File& f, const juce::AudioBuffer<float>& t, double hz, int bits)
    {
        auto flux = f.createOutputStream();
        if (flux == nullptr)
            return false;
        flux->setPosition (0);
        flux->truncate();
        std::unique_ptr<juce::OutputStream> sortie (std::move (flux));
        auto options = juce::AudioFormatWriterOptions().withSampleRate (hz).withNumChannels (t.getNumChannels()).withBitsPerSample (bits);
        if (bits == 32)
            options = options.withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
        auto w = juce::WavAudioFormat().createWriterFor (sortie, options);
        if (w == nullptr)
            return false;
        return w->writeFromAudioSampleBuffer (t, 0, t.getNumSamples()) && w->flush();
    }

    inline juce::AudioBuffer<float> lireWav (const juce::File& f, double& hz)
    {
        juce::AudioBuffer<float> t;
        auto flux = f.createInputStream();
        if (flux == nullptr)
            return t;
        std::unique_ptr<juce::AudioFormatReader> r (juce::WavAudioFormat().createReaderFor (flux.release(), true));
        if (r == nullptr || r->numChannels < 1 || r->sampleRate <= 0 || r->lengthInSamples <= 0 || r->lengthInSamples > (juce::int64) (r->sampleRate * Prise::maxBlocs))
            return t;
        hz = r->sampleRate;
        t.setSize (2, (int) r->lengthInSamples);
        if (! r->read (&t, 0, t.getNumSamples(), 0, true, true))
            t.setSize (0, 0);
        return t;
    }

    // Écrit dans un dossier provisoire, puis remplace : une coupure ne détruit pas la version précédente.
    inline bool sauver (const Studio& studio, const juce::File& dossier, const juce::String& plugin, const juce::MemoryBlock& etatPlugin)
    {
        const auto hz = studio.frequenceDesBoucles();
        auto base = studio.longueurBase();
        if (base <= 0)
            for (auto& b : studio.liste())
                if (! b->enPrise() && b->longueur > 0)
                    base = base <= 0 ? b->longueur.load() : juce::jmin (base, b->longueur.load());
        if (base <= 0)
            return false; // aucune boucle terminée : la version précédente vaut mieux qu'une session vide
        const auto neuf = dossier.getSiblingFile (dossier.getFileName() + ".nouveau");
        neuf.deleteRecursively();
        if (! neuf.createDirectory())
            return false;

        juce::XmlElement x ("RACK_SESSION");
        x.setAttribute ("version", 1);
        x.setAttribute ("frequence", hz);
        x.setAttribute ("base", juce::String (base));
        x.setAttribute ("tempsBase", studio.tempsDansBase());
        x.setAttribute ("bpm", studio.metronome.bpm.load());
        x.setAttribute ("mesure", studio.metronome.mesure.load());
        x.setAttribute ("plugin", plugin);
        int n = 0;
        for (auto& b : studio.liste())
        {
            if (b->enPrise() || b->longueur <= 0)
                continue;
            ++n;
            auto* e = x.createNewChildElement ("BOUCLE");
            e->setAttribute ("nom", b->nom);
            e->setAttribute ("detail", b->detail);
            e->setAttribute ("longueur", juce::String (b->longueur.load()));
            e->setAttribute ("volume", b->volume.load());
            e->setAttribute ("vitesse", b->vitesse.load());
            e->setAttribute ("muet", b->muet.load());
            e->setAttribute ("solo", b->solo.load());
            e->setAttribute ("lecture", b->lecture.load());
            e->setAttribute ("inverse", b->inverse.load());
            e->setAttribute ("couches", (int) b->prises.size());
            for (size_t c = 0; c < b->prises.size(); ++c)
                if (! ecrireWav (neuf.getChildFile ("boucle-" + juce::String (n) + "-couche-" + juce::String (c + 1) + ".wav"), lire (*b->prises[c], b->longueur), hz, 32))
                    return false;
        }
        if (! etatPlugin.isEmpty() && ! neuf.getChildFile ("plugin.etat").replaceWithData (etatPlugin.getData(), etatPlugin.getSize()))
            return false;
        if (! x.writeTo (neuf.getChildFile ("session.xml")))
            return false;

        const auto ancien = dossier.getSiblingFile (dossier.getFileName() + ".ancien");
        ancien.deleteRecursively();
        if (dossier.exists() && ! dossier.moveFileTo (ancien))
            return false;
        if (! neuf.moveFileTo (dossier))
        {
            ancien.moveFileTo (dossier);
            return false;
        }
        ancien.deleteRecursively();
        return true;
    }

    // Range un dossier sous un nom libre, pour ne pas écrire par-dessus. Rend sa nouvelle place, ou l'ancienne en cas d'échec.
    inline juce::File mettreDeCote (const juce::File& dossier)
    {
        const auto libre = dossier.getNonexistentSibling();
        return dossier.exists() && dossier.moveFileTo (libre) ? libre : dossier;
    }

    struct Contenu { juce::String plugin, erreur; juce::MemoryBlock etatPlugin; };

    // Remplace les boucles du studio. En cas d'erreur, elles restent telles quelles.
    inline Contenu charger (Studio& studio, const juce::File& dossier)
    {
        const auto rate = [] (const char* m) { return Contenu { {}, juce::String::fromUTF8 (m), {} }; };
        const auto x = juce::parseXMLIfTagMatches (dossier.getChildFile ("session.xml"), "RACK_SESSION");
        if (x == nullptr)
            return rate ("Cette session est illisible.");
        if (studio.frequence() <= 0)
            return rate ("Aucune interface audio ouverte.");

        const auto ancienne = x->getDoubleAttribute ("frequence");
        auto ancienneBase = x->getStringAttribute ("base").getLargeIntValue();
        const auto tempsBase = ancienneBase > 0 ? x->getDoubleAttribute ("tempsBase") : 0.0;
        if (ancienneBase <= 0) // sessions écrites par la 0.3.0 d'essai : la plus courte boucle divise les autres
            for (auto* e : x->getChildWithTagNameIterator ("BOUCLE"))
                if (const auto l = e->getStringAttribute ("longueur").getLargeIntValue(); l > 0)
                    ancienneBase = ancienneBase <= 0 ? l : juce::jmin (ancienneBase, l);
        if (ancienne <= 0 || ancienneBase <= 0)
            return rate ("Cette session est illisible.");
        const auto base = juce::roundToInt ((double) ancienneBase * studio.frequence() / ancienne);

        std::vector<std::unique_ptr<Boucle>> lues;
        int n = 0;
        for (auto* e : x->getChildWithTagNameIterator ("BOUCLE"))
        {
            ++n;
            auto b = std::make_unique<Boucle>();
            const auto tours = juce::jlimit<juce::int64> (1, 4096, juce::roundToInt ((double) e->getStringAttribute ("longueur").getLargeIntValue() / (double) ancienneBase));
            const auto longueur = tours * base; // multiple exact de la base, même après conversion
            if (longueur > (juce::int64) (studio.frequence() * Prise::maxBlocs))
                return rate ("Une boucle de cette session est trop longue.");
            for (int c = 1; c <= juce::jlimit (1, 200, e->getIntAttribute ("couches", 1)); ++c)
            {
                double hz = 0;
                const auto t = lireWav (dossier.getChildFile ("boucle-" + juce::String (n) + "-couche-" + juce::String (c) + ".wav"), hz);
                if (t.getNumSamples() == 0)
                    return rate ("Un fichier son de cette session manque ou est abîmé.");
                b->prises.push_back (versPrise (convertir (t, (int) longueur), (int) studio.frequence()));
            }
            b->nom = e->getStringAttribute ("nom");
            b->detail = e->getStringAttribute ("detail");
            b->longueur = longueur;
            b->volume = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("volume", 0.8));
            const auto v = (float) e->getDoubleAttribute ("vitesse", 1.0);
            b->vitesse = v == 0.5f || v == 2.0f ? v : 1.0f;
            b->muet = e->getBoolAttribute ("muet");
            b->solo = e->getBoolAttribute ("solo");
            b->lecture = e->getBoolAttribute ("lecture", true);
            b->inverse = e->getBoolAttribute ("inverse");
            lues.push_back (std::move (b));
        }

        if (studio.joue())
            studio.lireOuArreter();
        studio.toutSupprimer();
        studio.metronome.bpm = juce::jlimit (40.0, 240.0, x->getDoubleAttribute ("bpm", 120.0));
        studio.metronome.choisirMesure (x->getIntAttribute ("mesure", 2));
        for (auto& b : lues)
            studio.ajouter (std::move (b), base, tempsBase);

        Contenu r;
        r.plugin = x->getStringAttribute ("plugin");
        dossier.getChildFile ("plugin.etat").loadFileAsData (r.etatPlugin);
        return r;
    }

    inline bool aConvertir (const Studio& studio)
    {
        return studio.frequence() > 0 && ! studio.liste().empty() && ! juce::approximatelyEqual (studio.frequence(), studio.frequenceDesBoucles());
    }

    // La carte son a changé de fréquence : les boucles sont converties pour garder hauteur et durée.
    inline void suivreFrequence (Studio& studio, const juce::File& provisoire)
    {
        if (sauver (studio, provisoire, {}, {}))
            charger (studio, provisoire);
        provisoire.deleteRecursively();
    }

    // Ce qu'on entend de la boucle : volume, vitesse et sens compris.
    inline juce::AudioBuffer<float> rendre (const Boucle& b)
    {
        juce::AudioBuffer<float> t (2, (int) b.longueur);
        t.clear();
        for (auto& p : b.prises)
        {
            const auto couche = lire (*p, b.longueur);
            for (int c = 0; c < 2; ++c)
                t.addFrom (c, 0, couche, c, 0, t.getNumSamples());
        }
        if (b.inverse)
            t.reverse (0, t.getNumSamples());
        if (b.vitesse != 1.0f)
            t = convertir (t, juce::roundToInt ((float) t.getNumSamples() / b.vitesse.load()));
        t.applyGain (b.volume);
        return t;
    }

    // Un tour complet de toutes les boucles audibles.
    inline juce::AudioBuffer<float> rendreMix (const Studio& studio)
    {
        std::vector<juce::AudioBuffer<float>> parties;
        auto solo = false;
        for (auto& b : studio.liste())
            solo = solo || b->solo;
        int longueur = 0;
        for (auto& b : studio.liste())
            if (! b->enPrise() && b->longueur > 0 && b->lecture && ! b->muet && (! solo || b->solo))
            {
                parties.push_back (rendre (*b));
                longueur = juce::jmax (longueur, parties.back().getNumSamples());
            }
        juce::AudioBuffer<float> mix (2, longueur);
        mix.clear();
        for (auto& p : parties)
            for (int depart = 0; depart < longueur; depart += p.getNumSamples())
                for (int c = 0; c < 2; ++c)
                    mix.addFrom (c, depart, p, c, 0, juce::jmin (p.getNumSamples(), longueur - depart));
        return mix;
    }
}
