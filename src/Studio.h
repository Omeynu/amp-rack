#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Moteur du studio : boucles synchronisées, métronome, enregistrement.
// Le fil audio n'alloue rien, ne libère rien et n'attend jamais. Il avance par tronçons, sauf dans une prise en cours. L'interface publie des listes neuves,
// puis attend que le fil audio ait fini son bloc avant de détruire les anciennes.

// Prise stéréo par blocs d'une seconde : la durée n'est pas connue d'avance.
class Prise
{
public:
    static constexpr int maxBlocs = 1200; // 20 minutes

    explicit Prise (int tailleBloc) : taille (tailleBloc) {}

    void reserver (int echantillons)
    {
        while (prets.load() * (juce::int64) taille < echantillons && prets.load() < maxBlocs)
        {
            blocs[(size_t) prets.load()].reset (new float[(size_t) taille * 2]());
            prets.fetch_add (1); // publié une fois rempli : le fil audio ne voit que des blocs complets
        }
    }

    juce::int64 capacite() const { return prets.load() * (juce::int64) taille; }

    // Division sur 32 bits, bien moins chère que sur 64 : 20 minutes tiennent largement.
    float* a (juce::int64 i) const
    {
        const auto n = (juce::uint32) i, t = (juce::uint32) taille;
        return blocs[n / t].get() + (size_t) (n % t) * 2;
    }

    const int taille;
    std::atomic<bool> sortante { false }; // couche annulée : s'éteint avant d'être retirée
    std::atomic<float> gain { 1.0f };     // écrit par le fil audio

private:
    std::array<std::unique_ptr<float[]>, maxBlocs> blocs;
    std::atomic<int> prets { 0 };
};

struct Boucle
{
    enum Etat { reservee, attente, enregistre, finition, joue, superpose };

    // Écrits par l'interface
    juce::String nom, detail;
    std::atomic<float> volume { 0.8f }, vitesse { 1.0f };
    std::atomic<bool> muet { false }, solo { false }, lecture { true }, inverse { false }, sortante { false }; // sortante : s'éteint avant d'être supprimée
    std::vector<std::shared_ptr<Prise>> prises; // la première, puis les couches

    // Écrits par le fil audio
    std::atomic<int> etat { joue };
    std::atomic<juce::int64> longueur { 0 };
    std::atomic<float> avancement { 0 };
    juce::int64 debut = 0, fin = -1; // sur l'horloge des boucles ; fin < 0 : pas encore demandée
    std::atomic<float> gain { 0.0f };
    float vitesseLue = 1.0f, rampe = 0; // rampe : bords de la couche en cours
    bool inverseLue = false, bascule = false, sortieCouche = false; // bascule : fondu bref autour d'un changement de vitesse ou de sens

    bool enPrise() const { const auto e = etat.load(); return e != joue && e != superpose; }
};

class Studio
{
public:
    static constexpr int maxCanaux = 2;

    // Mesures, sons et rythmes du métronome des Archetypes, dans le même ordre.
    struct Mesure { int temps, division; std::array<int, 4> groupes; };

    static const std::vector<Mesure>& mesures()
    {
        static const std::vector<Mesure> m { { 2, 4, {} }, { 3, 4, {} }, { 4, 4, {} }, { 5, 4, {} }, { 6, 4, {} }, { 7, 4, {} }, { 8, 4, {} }, { 9, 4, {} }, { 10, 4, {} }, { 11, 4, {} }, { 12, 4, {} }, { 13, 4, {} },
                                             { 3, 8, { 3 } }, { 6, 8, { 3, 3 } }, { 9, 8, { 3, 3, 3 } }, { 12, 8, { 3, 3, 3, 3 } }, { 5, 8, { 3, 2 } }, { 5, 8, { 2, 3 } },
                                             { 7, 8, { 3, 2, 2 } }, { 7, 8, { 2, 3, 2 } }, { 7, 8, { 2, 2, 3 } } };
        return m;
    }

    static juce::String nomMesure (int i)
    {
        const auto& m = mesures()[(size_t) i];
        juce::String n (m.temps);
        n << "/" << m.division;
        if (m.temps == 5 || m.temps == 7)
            if (m.division == 8)
            {
                n << " (" << m.groupes[0];
                for (size_t g = 1; g < 4 && m.groupes[g] > 0; ++g)
                    n << "+" << m.groupes[g];
                n << ")";
            }
        return n;
    }

    enum EtatTemps { silence, faible, fort };

    struct Metronome
    {
        std::atomic<bool> actif { false }, decompte { true };
        std::atomic<double> bpm { 120.0 };
        std::atomic<int> mesure { 2 }, temps { 4 }, division { 4 }, son { 0 }, subdivision { 1 };
        std::atomic<float> volume { 0.6f }, pan { 0.0f }; // pan de -1 à 1
        std::array<std::atomic<int>, 13> etats;
        std::atomic<int> tempsAffiche { -1 };

        Metronome() { choisirMesure (2); }

        void choisirMesure (int i)
        {
            mesure = juce::jlimit (0, (int) mesures().size() - 1, i);
            const auto& m = mesures()[(size_t) mesure.load()];
            temps = m.temps;
            division = m.division;
            for (int t = 0; t < (int) etats.size(); ++t)
                etats[(size_t) t] = debutDeGroupe (t) ? fort : faible;
        }

        // En /4 chaque temps compte ; en /8, le premier de chaque groupe.
        bool debutDeGroupe (int t) const
        {
            const auto& m = mesures()[(size_t) mesure.load()];
            if (m.groupes[0] == 0)
                return true;
            int d = 0;
            for (auto g : m.groupes)
            {
                if (t == d) return g > 0;
                d += g;
            }
            return false;
        }
    };

    Metronome metronome;

    //================================================================ fil audio
    void preparer (double frequence)
    {
        if (! juce::exactlyEqual (frequence, hz.load()))
            arreterEnregistrement(); // un WAV n'a qu'une fréquence : la suite serait jouée trop vite ou trop lentement
        hz = frequence;
        horloge = 0;
        battement = 0;
        clic = {};
    }

    void arreter() { enMarche = false; }
    void demarrer() { enMarche = true; }

    // Retard entre ce qui est entendu et ce qui revient enregistré.
    void fixerLatence (int echantillons) { latence = juce::jmax (0, echantillons); }

    // « sortie » contient le son du plugin ; les boucles puis le clic y sont ajoutés.
    void traiter (const float* const* entree, int canauxEntree, float* const* sortie, int canauxSortie, int n)
    {
        const auto* liste = boucles.load();
        auto* enr = enregistreur.load();
        lireCommandes (*liste);

        auto unSolo = false;
        for (auto& l : *liste)
            unSolo = unSolo || l.boucle->solo;

        for (int fait = 0; fait < n;)
        {
            // La première prise fixe la base sur laquelle le métronome se cale : un échantillon à la fois jusqu'à sa fin.
            auto m = base == 0 && ! liste->empty() ? 1 : juce::jmin (n - fait, troncon);
            const auto mesure = avancerMetronome (m);
            if (! liste->empty() || enr != nullptr || clic.age >= 0)
            {
                static constexpr float vide[troncon] {};
                const float* g = canauxSortie > 0 ? sortie[0] + fait : vide;
                const float* d = canauxSortie > 1 ? sortie[1] + fait : g;
                float mg[troncon], md[troncon]; // à part : une prise lit encore le son du plugin
                std::copy_n (g, m, mg);
                std::copy_n (d, m, md);
                for (auto& l : *liste)
                    avancerBoucle (l, g, d, mg, md, m, unSolo, mesure);

                if (enr != nullptr)
                {
                    const float* bg = canauxEntree > 0 ? entree[0] + fait : vide;
                    enr->ajouter (mg, md, bg, canauxEntree > 1 ? entree[1] + fait : bg, m);
                }

                if (clic.age >= 0)
                {
                    const auto p = metronome.pan.load();
                    for (int i = 0; i < m; ++i)
                    {
                        const auto c = sonClic();
                        mg[i] += c * juce::jmin (1.0f, 1.0f - p);
                        md[i] += c * juce::jmin (1.0f, 1.0f + p);
                    }
                }
                if (canauxSortie > 0) std::copy_n (mg, m, sortie[0] + fait);
                if (canauxSortie > 1) std::copy_n (md, m, sortie[1] + fait);
            }
            if (transport)
                horloge += m;
            fait += m;
        }
        compteur.fetch_add (1);
    }

    //================================================================ interface
    ~Studio()
    {
        enMarche = false;
        arreterEnregistrement();
        delete boucles.exchange (nullptr);
    }

    const std::vector<std::unique_ptr<Boucle>>& liste() const { return toutes; }
    double frequence() const { return hz; }
    double frequenceDesBoucles() const { return hzBoucles; } // celle de leur prise, tant qu'elles ne sont pas converties
    juce::int64 longueurBase() const { return base; }
    double tempsDansBase() const { return tempsDeBase; }
    bool joue() const { return transport; }

    Boucle* enCours() const
    {
        for (auto& b : toutes)
            if (b->enPrise())
                return b.get();
        return nullptr;
    }

    // Commence une boucle : tout de suite, à la mesure si le métronome tourne, ou au tour suivant de la première boucle.
    Boucle* nouvelle (const juce::String& nom, const juce::String& detail)
    {
        if (enCours() != nullptr || hz <= 0)
            return nullptr;
        if (toutes.empty())
            hzBoucles = hz;
        auto b = std::make_unique<Boucle>();
        b->nom = nom;
        b->detail = detail;
        b->etat = Boucle::reservee; // le fil audio l'ignore jusqu'à la commande, qui fixe d'abord quand commencer
        b->prises.push_back (std::make_shared<Prise> ((int) hz));
        b->prises[0]->reserver ((int) hz * 4);
        auto* brut = b.get();
        toutes.push_back (std::move (b));
        publier();
        commander ({ Commande::prendre, brut });
        return brut;
    }

    void terminer() { if (auto* b = enCours()) commander ({ Commande::finirPrise, b }); }

    bool peutSuperposer (const Boucle& b) const { return b.etat == Boucle::joue && b.vitesse == 1.0f && ! b.inverse && transport && enCours() == nullptr; }

    void superposer (Boucle& b)
    {
        if (b.etat == Boucle::superpose)
            return commander ({ Commande::finirCouche, &b });
        if (! peutSuperposer (b))
            return;
        auto couche = std::make_shared<Prise> (b.prises[0]->taille);
        couche->reserver ((int) b.longueur + 1);
        modifierPrises (b, [&] (auto& p) { p.push_back (couche); });
        commander ({ Commande::commencerCouche, &b });
    }

    bool peutAnnuler (const Boucle& b) const { return b.prises.size() > 1 && b.etat == Boucle::joue; }

    void annulerCouche (Boucle& b)
    {
        if (! peutAnnuler (b))
            return;
        auto& couche = *b.prises.back();
        couche.sortante = true;
        attendre ([&] { return couche.gain <= 0 || b.gain <= 0; });
        modifierPrises (b, [] (auto& p) { p.pop_back(); });
    }

    void supprimer (Boucle& b)
    {
        const auto i = std::find_if (toutes.begin(), toutes.end(), [&] (auto& p) { return p.get() == &b; });
        if (i == toutes.end())
            return;
        b.sortante = true;
        attendre ([&] { return b.gain <= 0; });
        auto partie = std::move (*i);
        toutes.erase (i);
        publier(); // rend la main quand le fil audio ne la voit plus
        if (toutes.empty())
        {
            // Tout de suite, pas par une commande : elle effacerait la base d'une session chargée juste après.
            base = 0;
            tempsDeBase = 0;
            transport = false;
            commander ({ Commande::rembobiner, nullptr });
        }
    }

    // Retire les boucles arrêtées avant d'avoir commencé. Vrai s'il y en avait.
    bool retirerVides()
    {
        for (auto& b : toutes)
            if (b->etat == Boucle::joue && b->longueur == 0)
            {
                supprimer (*b);
                return true;
            }
        return false;
    }

    void toutSupprimer()
    {
        for (auto& b : toutes)
            b->sortante = true; // toutes s'éteignent ensemble
        while (! toutes.empty())
            supprimer (*toutes.back());
    }

    // Rend la main quand le fil audio a fini le bloc en cours et un autre.
    void attendreFilAudio() const { attendre ([this, depart = compteur.load()] { return compteur.load() - depart >= 2; }); }

    void lireOuArreter() { commander ({ transport ? Commande::arreterTout : Commande::lireTout, nullptr }); }

    // Un changement de tempo défait le lien entre le clic et des boucles déjà enregistrées, qui gardent leur vitesse.
    void changerTempo (double bpm)
    {
        metronome.bpm = juce::jlimit (40.0, 240.0, bpm);
        tempsDeBase = 0;
    }

    // À appeler régulièrement : garde de l'avance de mémoire sur la prise en cours.
    void entretenir()
    {
        if (auto* b = enCours())
        {
            auto& p = *b->prises[0];
            p.reserver ((int) juce::jmin<juce::int64> (ecrits.load() + (juce::int64) hz * 4, (juce::int64) p.taille * Prise::maxBlocs));
            if (p.capacite() >= (juce::int64) p.taille * Prise::maxBlocs && ecrits.load() > p.capacite() - (juce::int64) hz * 2)
                terminer();
        }
    }

    // Boucle rechargée d'une session, déjà à la bonne fréquence.
    Boucle* ajouter (std::unique_ptr<Boucle> b, juce::int64 longueurDeBase, double tempsDansLaBase)
    {
        auto* brut = b.get();
        hzBoucles = hz;
        base = longueurDeBase;
        tempsDeBase = tempsDansLaBase;
        toutes.push_back (std::move (b));
        publier();
        return brut;
    }

    bool enregistrementEnCours() const { return enregistreur.load() != nullptr; }
    bool ecritureEnEchec() const { const auto* e = enregistreur.load(); return e != nullptr && e->echec; } // disque plein ou débranché

    // Deux WAV 24 bits : le son final et la guitare sans effet. Rend un message d'erreur, vide si tout va bien.
    juce::String commencerEnregistrement (const juce::File& fichierFinal, const juce::File& fichierBrut)
    {
        if (enregistreur.load() != nullptr || hz <= 0)
            return "Aucune interface audio ouverte.";
        auto e = std::make_unique<Enregistreur>();
        e->sorties[0] = ouvrir (fichierFinal, e->echec);
        e->sorties[1] = ouvrir (fichierBrut, e->echec);
        if (e->sorties[0] == nullptr || e->sorties[1] == nullptr)
            return juce::String::fromUTF8 ("Impossible d'écrire dans ") + fichierFinal.getParentDirectory().getFullPathName();
        enregistreur = e.release();
        return {};
    }

    // Faux s'il manque des passages dans la prise.
    bool arreterEnregistrement()
    {
        std::unique_ptr<Enregistreur> e (enregistreur.exchange (nullptr));
        if (e == nullptr)
            return true;
        attendreFilAudio();
        e->vider(); // le reste du tampon
        for (auto& s : e->sorties)
            s.reset(); // attend la fin de l'écriture sur disque
        return ! e->perte && ! e->echec;
    }

    // Position en temps, pour les plugins synchronisés.
    juce::AudioPlayHead::PositionInfo position() const
    {
        juce::AudioPlayHead::PositionInfo p;
        const auto num = metronome.temps.load(), den = metronome.division.load();
        p.setBpm (metronome.bpm.load());
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { num, den });
        const auto noires = battement * 4.0 / den;
        p.setPpqPosition (noires);
        p.setPpqPositionOfLastBarStart (std::floor (battement / num) * num * 4.0 / den);
        p.setTimeInSamples ((juce::int64) (hz > 0 ? noires * 60.0 / metronome.bpm.load() * hz : 0.0));
        p.setTimeInSeconds (noires * 60.0 / metronome.bpm.load());
        p.setIsPlaying (metronome.actif.load() || transport);
        return p;
    }

private:
    // Ce que voit le fil audio : une copie, que l'interface remplace d'un coup.
    struct Lue { Boucle* boucle; std::vector<Prise*> prises; };
    using Liste = std::vector<Lue>;

    static constexpr int troncon = 256; // échantillons traités d'une traite

    struct Commande
    {
        enum Type { prendre, finirPrise, commencerCouche, finirCouche, lireTout, arreterTout, rembobiner };
        Type type;
        Boucle* boucle;
    };

    struct Enregistreur
    {
        static constexpr int tampon = 512;
        std::atomic<bool> perte { false }, echec { false }; // tampon débordé ; écriture refusée. Avant « sorties », qui s'en servent jusqu'au bout
        std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> sorties[2];
        float final[2][tampon], brut[2][tampon];
        int rempli = 0;

        void ajouter (const float* fg, const float* fd, const float* bg, const float* bd, int n)
        {
            for (int fait = 0; fait < n;)
            {
                const auto k = juce::jmin (n - fait, tampon - rempli);
                std::copy_n (fg + fait, k, final[0] + rempli);
                std::copy_n (fd + fait, k, final[1] + rempli);
                std::copy_n (bg + fait, k, brut[0] + rempli);
                std::copy_n (bd + fait, k, brut[1] + rempli);
                fait += k;
                if ((rempli += k) == tampon)
                    vider();
            }
        }

        void vider()
        {
            const float* f[] { final[0], final[1] };
            const float* b[] { brut[0], brut[1] };
            if (rempli > 0 && ! (sorties[0]->write (f, rempli) & (int) sorties[1]->write (b, rempli)))
                perte = true;
            rempli = 0;
        }
    };

    // JUCE ne signale pas un échec d'écriture sur son fil : le flux le retient.
    struct Flux : juce::FileOutputStream
    {
        Flux (const juce::File& f, std::atomic<bool>& e) : juce::FileOutputStream (f), echec (e) {}
        ~Flux() override { flush(); }
        bool write (const void* d, size_t n) override { return noter (juce::FileOutputStream::write (d, n)); }
        void flush() override { juce::FileOutputStream::flush(); noter (true); }
        bool noter (bool ok) { ok = ok && getStatus().wasOk(); if (! ok) echec = true; return ok; }
        std::atomic<bool>& echec;
    };

    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> ouvrir (const juce::File& f, std::atomic<bool>& echec)
    {
        if (! f.getParentDirectory().createDirectory() || f.exists())
            return nullptr;
        auto flux = std::make_unique<Flux> (f, echec);
        if (flux->failedToOpen())
            return nullptr;
        std::unique_ptr<juce::OutputStream> sortie (std::move (flux));
        auto w = juce::WavAudioFormat().createWriterFor (sortie, juce::AudioFormatWriterOptions().withSampleRate (hz).withNumChannels (2).withBitsPerSample (24));
        if (w == nullptr)
            return nullptr;
        if (! ecriture.isThreadRunning())
            ecriture.startThread();
        auto fil = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (w.release(), ecriture, 1 << 18);
        fil->setFlushInterval ((int) hz * 5); // en-tête tenu à jour : un plantage ne perd que les dernières secondes
        return fil;
    }

    void commander (Commande c)
    {
        const auto w = file.write (1);
        if (w.blockSize1 > 0)
            commandes[(size_t) w.startIndex1] = c;
    }

    // Une demi-seconde au plus : une carte son bloquée ne bloque pas l'interface.
    template <typename F>
    void attendre (F&& fini) const
    {
        for (int i = 0; i < 500 && enMarche && ! fini(); ++i)
            juce::Thread::sleep (1);
    }

    void publier()
    {
        auto* neuve = new Liste();
        for (auto& b : toutes)
        {
            auto& l = neuve->emplace_back();
            l.boucle = b.get();
            for (auto& p : b->prises)
                l.prises.push_back (p.get());
        }
        std::unique_ptr<const Liste> ancienne (boucles.exchange (neuve));
        attendreFilAudio();
    }

    // Les anciennes prises vivent jusqu'à ce que le fil audio ait reçu les nouvelles : la boucle ne s'interrompt pas.
    template <typename F>
    void modifierPrises (Boucle& b, F&& changement)
    {
        const auto anciennes = b.prises;
        changement (b.prises);
        publier();
    }

    void lireCommandes (const Liste& l)
    {
        const auto r = file.read (file.getNumReady());
        const auto executer = [&] (int i)
        {
            const auto c = commandes[(size_t) i];
            auto* b = c.boucle;
            if (b != nullptr && std::none_of (l.begin(), l.end(), [b] (auto& p) { return p.boucle == b; }))
                return; // supprimée entre-temps
            switch (c.type)
            {
                case Commande::prendre:
                    ecrits = 0;
                    b->fin = -1;
                    b->debut = -1;
                    if (base == 0)
                    {
                        attenteTemps = metronome.actif ? (metronome.decompte ? 1 : 0) : -1;
                        if (metronome.actif && metronome.decompte)
                            battement = std::floor (battement); // le décompte repart sur un temps
                        decompteFait = 0;
                    }
                    b->etat = Boucle::attente;
                    break;
                case Commande::finirPrise:
                    if (b->etat == Boucle::attente)
                    {
                        b->etat = Boucle::joue; // arrêtée avant d'avoir commencé : longueur nulle, l'interface la retire
                        break;
                    }
                    if (b->etat == Boucle::enregistre && b->fin < 0)
                        b->fin = b->debut + arrondir (horloge - b->debut);
                    break;
                case Commande::commencerCouche: b->rampe = 0; b->sortieCouche = false; b->etat = Boucle::superpose; break;
                case Commande::finirCouche:     b->sortieCouche = true; break;
                case Commande::lireTout:
                    horloge = 0;
                    for (auto& p : l)
                        p.boucle->debut = 0;
                    transport = true;
                    break;
                case Commande::arreterTout:     transport = false; break;
                case Commande::rembobiner:      horloge = 0; break;
            }
        };
        for (int i = 0; i < r.blockSize1; ++i) executer (r.startIndex1 + i);
        for (int i = 0; i < r.blockSize2; ++i) executer (r.startIndex2 + i);
    }

    // Durée finale d'une prise : libre, en mesures, ou 1, 2, 4, 8... fois la première boucle.
    juce::int64 arrondir (juce::int64 duree)
    {
        const auto maximum = hz * Prise::maxBlocs; // au-delà, la session ne se rouvrirait plus
        if (base > 0)
        {
            juce::int64 k = 1;
            while (k * base < duree - base * 15 / 100) // un arrêt un peu tardif ne double pas la boucle
                k *= 2;
            return juce::jmin (k, juce::jmax<juce::int64> (1, (juce::int64) maximum / base)) * base;
        }
        if (attenteTemps < 0)
            return juce::jmax<juce::int64> (duree, (juce::int64) (hz / 10));
        const auto mesure = metronome.temps * echantillonsParTemps();
        const auto k = juce::jmax (1.0, juce::jmin (std::ceil ((double) duree / mesure - 0.15), std::floor (maximum / mesure)));
        tempsDeBase = k * metronome.temps;
        return juce::roundToInt (k * mesure);
    }

    double echantillonsParTemps() const { return hz * 60.0 / metronome.bpm.load() * 4.0 / metronome.division.load(); }

    // Avance de m échantillons, m étant réduit pour qu'un temps ne tombe que sur le premier. Vrai au début d'une mesure.
    bool avancerMetronome (int& m)
    {
        const auto sub = juce::jmax (1, metronome.subdivision.load());
        const auto longueurBase = (double) base.load(), tempsBase = tempsDeBase.load(), increment = 1.0 / echantillonsParTemps();
        const auto cale = longueurBase > 0 && tempsBase > 0 && transport; // calé sur les boucles : aucune dérive
        const auto apres = [&] (int k) { return cale ? (double) (horloge + k) / longueurBase * tempsBase : battement + k * increment; };
        const auto rang = [sub] (double b) { return (juce::int64) std::floor (b * sub + 1e-9); };
        const auto pas = rang (battement), suivant = rang (apres (1));
        while (m > 1 && rang (apres (m)) != suivant)
            m /= 2;
        battement = apres (m);
        if (pas == suivant && ! premierTemps)
            return false;
        premierTemps = false;
        const auto surTemps = suivant % sub == 0;
        const auto temps = (int) ((suivant / sub) % juce::jmax (1, metronome.temps.load()));
        if (! metronome.actif)
        {
            metronome.tempsAffiche = -1;
            return surTemps && temps == 0;
        }
        if (surTemps)
            metronome.tempsAffiche = temps;
        const auto etat = metronome.etats[(size_t) juce::jlimit (0, 12, temps)].load();
        if (etat != silence)
            clic = { 0, ! surTemps ? 0.35f : etat == fort ? 1.0f : 0.55f, ! surTemps ? Clic::entre : temps == 0 ? Clic::premier : Clic::courant };
        return surTemps && temps == 0;
    }

    struct Clic
    {
        enum Role { premier, courant, entre };
        int age = -1;
        float force = 0;
        Role role = courant;
    };

    // Sons synthétisés dans l'esprit des six d'origine : rien n'est repris des plugins.
    float sonClic()
    {
        if (clic.age < 0)
            return 0;
        const auto t = (double) clic.age++ / hz;
        if (t > 0.25)
        {
            clic.age = -1;
            return 0;
        }
        const auto sinus = [t] (double f) { return std::sin (juce::MathConstants<double>::twoPi * f * t); };
        const auto carre = [&sinus] (double f) { return sinus (f) >= 0 ? 1.0 : -1.0; };
        const auto bruit = [this] { return (double) hasard.nextFloat() * 2 - 1; };
        const auto chute = [t] (double v) { return std::exp (-t * v); };
        const auto un = clic.role == Clic::premier, sub = clic.role == Clic::entre;
        double v = 0;
        switch (metronome.son.load())
        {
            case 1: // bloc et shaker
                v = sub ? bruit() * chute (70) * juce::jmin (1.0, t * 200) * 0.8 : (sinus (un ? 1250 : 850) + sinus (un ? 3300 : 2300) * 0.4 * chute (200)) * chute (110);
                break;
            case 2: // cloche
                v = (carre (un ? 800 : 640) + carre (un ? 1186 : 948)) * 0.32 * chute (sub ? 60 : 22);
                break;
            case 3: // numérique
                v = carre (un ? 2400 : sub ? 1200 : 1800) * 0.45 * (t < 0.018 ? 1.0 : 0.0);
                break;
            case 4: // batterie
            case 5: // batterie douce
            {
                const auto doux = metronome.son.load() == 5;
                if (sub)     v = bruit() * chute (doux ? 160 : 90) * (doux ? 0.4 : 0.7);
                else if (un) v = std::sin (juce::MathConstants<double>::twoPi * (50 * t + (doux ? 1.6 : 3.2) * (1 - chute (32)))) * chute (doux ? 16 : 12);
                else         v = bruit() * chute (doux ? 45 : 28) * (doux ? 0.35 : 0.6) + sinus (doux ? 170 : 200) * chute (35) * 0.5;
                break;
            }
            default: v = sinus (un ? 1600 : sub ? 800 : 1000) * chute (70); break;
        }
        return (float) v * clic.force * metronome.volume.load();
    }

    static constexpr int fondu = 256; // raccord de boucle et bords de couche, sans clic

    void ecrire (Prise& p, juce::int64 i, float g, float d, bool ajouter)
    {
        if (i < 0 || i >= p.capacite())
            return;
        auto* s = p.a (i);
        s[0] = ajouter ? s[0] + g : g;
        s[1] = ajouter ? s[1] + d : d;
    }

    void avancerBoucle (const Lue& l, const float* g, const float* d, float* mg, float* md, int m, bool unSolo, bool mesure)
    {
        if (l.boucle->etat == Boucle::joue)
            return lire (l, 0, m, unSolo, mg, md);
        // Une prise en cours change d'état et relit ce qu'elle vient d'écrire : un échantillon à la fois.
        for (int j = 0; j < m; ++j)
            if (capter (l, j, g[j], d[j], mesure))
                lire (l, j, 1, unSolo, mg, md);
    }

    // Enregistre l'échantillon j du tronçon. Vrai si la boucle s'entend déjà.
    bool capter (const Lue& l, int j, float g, float d, bool mesure)
    {
        auto& b = *l.boucle;
        if (b.etat == Boucle::reservee)
            return false;
        if (b.etat == Boucle::attente)
        {
            if (base > 0)
            {
                if (! transport || (horloge + j) % base != 0)
                    return false;
            }
            else if (attenteTemps >= 0)
            {
                if (! mesure)
                    return false;
                if (decompteFait++ < attenteTemps)
                    return false;
                horloge = 0;
            }
            else
                horloge = 0;
            transport = true;
            b.debut = horloge + j;
            b.etat = Boucle::enregistre;
        }

        const auto ici = transport ? horloge + j : horloge;
        if (const auto e = b.etat.load(); e == Boucle::enregistre || e == Boucle::finition)
        {
            // Le son joué maintenant répond à ce qui était entendu « latence » plus tôt.
            const auto i = ici - b.debut - latence;
            const auto fin = b.fin >= 0 ? b.fin - b.debut : std::numeric_limits<juce::int64>::max();
            if (i >= 0 && i < fin)
            {
                const auto f = i < fondu ? (float) i / fondu : 1.0f;
                ecrire (*l.prises[0], i, g * f, d * f, false);
                ecrits = i;
            }
            else if (i >= fin && i < fin + fondu) // la fin du son déborde en fondu sur le début
            {
                const auto f = 1.0f - (float) (i - fin) / fondu;
                ecrire (*l.prises[0], i - fin, g * f, d * f, true);
            }
            if (e == Boucle::enregistre && b.fin >= 0 && ici >= b.fin)
            {
                b.longueur = b.fin - b.debut;
                if (base == 0)
                    base = b.longueur.load();
                b.etat = Boucle::finition;
            }
            if (b.fin >= 0 && i >= fin + fondu)
                b.etat = Boucle::joue;
            if (b.etat == Boucle::enregistre)
                return false;
        }

        if (const auto longueur = b.longueur.load(); b.etat == Boucle::superpose && transport && longueur > 0)
        {
            // Bords adoucis ; la couche s'arrête quand la rampe est revenue à zéro.
            b.rampe = juce::jlimit (0.0f, 1.0f, b.rampe + (b.sortieCouche ? -1.0f : 1.0f) / fondu);
            auto i = (ici - b.debut - latence) % longueur;
            if (i < 0) i += longueur;
            ecrire (*l.prises.back(), i, g * b.rampe, d * b.rampe, true);
            if (b.sortieCouche && b.rampe <= 0)
            {
                b.sortieCouche = false;
                b.etat = Boucle::joue;
            }
        }
        return true;
    }

    // Ajoute au mélange les échantillons j à j + m du tronçon.
    void lire (const Lue& l, int j, int m, bool unSolo, float* mg, float* md)
    {
        auto& b = *l.boucle;
        const auto longueur = b.longueur.load();
        if (longueur <= 0)
            return;

        const auto avance = transport ? 1 : 0; // à l'arrêt, le fondu de sortie se fait sur place
        // Changer de vitesse ou de sens fait sauter la lecture ailleurs : on attend le silence pour le faire.
        const auto voulue = b.vitesse.load();
        const auto sens = b.inverse.load();
        auto change = ! juce::exactlyEqual (voulue, b.vitesseLue) || sens != b.inverseLue;
        b.bascule = b.bascule || change;
        if (change && b.gain <= 0)
        {
            b.vitesseLue = voulue;
            b.inverseLue = sens;
            change = false;
        }
        const auto vitesse = (double) b.vitesseLue;
        const auto inverse = b.inverseLue;
        const auto position = [&, temps = horloge - b.debut] (int k)
        {
            const auto p = std::fmod ((double) (temps + (j + k) * avance) * vitesse, (double) longueur);
            return p < 0 ? p + (double) longueur : p;
        };
        b.avancement = (float) (position (m - 1) / (double) longueur);

        const auto entendue = avance != 0 && b.lecture && ! b.muet && ! b.sortante && (! unSolo || b.solo);
        const auto cible = entendue && ! change ? b.volume.load() : 0.0f;
        if (b.gain <= 0 && cible <= 0)
            return;

        float sg[troncon], sd[troncon];
        std::fill_n (sg, m, 0.0f);
        std::fill_n (sd, m, 0.0f);
        for (auto* p : l.prises)
        {
            const auto capacite = p->capacite();
            const auto depart = p->gain.load(), pente = p->sortante ? 1.0f / fondu : 0.0f;
            const auto force = [=] (int k) { return juce::jmax (0.0f, depart - pente * (float) k); };
            p->gain = force (m);
            auto pos = position (0);
            if (avance != 0 && vitesse == 1.0 && ! inverse) // positions entières qui se suivent : copie morceau par morceau
            {
                auto i = (juce::int64) pos;
                for (int k = 0; k < m;)
                {
                    const auto suite = (int) juce::jmin<juce::int64> (m - k, longueur - i, p->taille - i % p->taille);
                    if (i < capacite)
                    {
                        const auto* s = p->a (i);
                        for (int q = 0; q < suite; ++q)
                        {
                            sg[k + q] += s[2 * q] * force (k + q);
                            sd[k + q] += s[2 * q + 1] * force (k + q);
                        }
                    }
                    k += suite;
                    i = i + suite < longueur ? i + suite : 0;
                }
                continue;
            }
            for (int k = 0; k < m; ++k)
            {
                const auto x = inverse ? juce::jmax (0.0, (double) longueur - 1 - pos) : pos;
                const auto i0 = (juce::int64) x;
                const auto i1 = i0 + 1 < longueur ? i0 + 1 : 0;
                const auto f = (float) (x - (double) i0);
                if (i0 < capacite && i1 < capacite)
                {
                    const auto *a = p->a (i0), *c = p->a (i1);
                    sg[k] += (a[0] + (c[0] - a[0]) * f) * force (k);
                    sd[k] += (a[1] + (c[1] - a[1]) * f) * force (k);
                }
                pos += vitesse * avance; // exact : la vitesse vaut 0,5, 1 ou 2
                if (pos >= (double) longueur)
                    pos = std::fmod (pos, (double) longueur);
            }
        }

        auto gain = b.gain.load();
        const auto pas = b.bascule ? juce::jmax (1.0f / fondu, (float) (200.0 / hz)) : 1.0f / fondu; // 5 ms
        for (int k = 0; k < m; ++k)
        {
            if (! juce::exactlyEqual (gain, cible))
                gain += juce::jlimit (-pas, pas, cible - gain);
            mg[j + k] += sg[k] * gain;
            md[j + k] += sd[k] * gain;
        }
        b.gain = gain;
        b.bascule = b.bascule && (change || ! juce::exactlyEqual (gain, cible));
    }

    std::vector<std::unique_ptr<Boucle>> toutes;
    double hzBoucles = 0;
    std::atomic<const Liste*> boucles { new Liste() };
    std::atomic<Enregistreur*> enregistreur { nullptr };
    std::atomic<juce::uint32> compteur { 0 };
    std::atomic<bool> enMarche { false }, transport { false };
    std::atomic<double> hz { 0 };
    std::atomic<int> latence { 0 };
    std::atomic<juce::int64> base { 0 }, ecrits { 0 };
    std::atomic<double> tempsDeBase { 0 };

    juce::AbstractFifo file { 64 };
    std::array<Commande, 64> commandes {};

    // Fil audio seulement
    juce::int64 horloge = 0;
    double battement = 0;
    int attenteTemps = -1, decompteFait = 0;
    bool premierTemps = true;
    Clic clic;
    juce::Random hasard;

    juce::TimeSliceThread ecriture { "Rack enregistrement" };
};
