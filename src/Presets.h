#pragma once
#include "Plugins.h"
#include <set>

// Presets Neural DSP : ValueTree JUCE binaires (malgré l'extension .xml), rangés par plugin
// dans C:\ProgramData\Neural DSP\<plugin>\ ; le sous-dossier « User » contient ceux de l'utilisateur.
struct Preset
{
    juce::File fichier;
    juce::String plugin, dossier; // nom du fichier VST3 sans extension ; sous-dossier relatif
    juce::int64 uid = fichier.hashCode64(); // ce par quoi le plugin désigne son preset

    juce::String nom() const        { return fichier.getFileNameWithoutExtension(); }
    juce::String cle() const        { return plugin + "/" + dossier + "/" + nom(); }

    // « Artists/Bob » -> « Bob » ; vide à la racine.
    juce::String groupe() const     { return dossier.startsWith ("Artists/") ? dossier.substring (8) : dossier; }
    bool deLUtilisateur() const     { return dossier == "User" || dossier.startsWith ("User/"); }
};

inline constexpr juce::int64 tailleMaxPreset = 4 * 1024 * 1024;

using Favoris = std::set<juce::String>; // clés de presets

// Date de chaque dossier lu : elle change dès qu'un fichier y est ajouté, retiré ou renommé.
using DatesDossiers = std::vector<std::pair<juce::File, juce::int64>>;

inline bool inchanges (const DatesDossiers& dossiers)
{
    return std::all_of (dossiers.begin(), dossiers.end(), [] (auto& d) { return d.first.getLastModificationTime().toMilliseconds() == d.second; });
}

inline std::vector<Preset> listerPresets (const juce::File& racine, const juce::StringArray& plugins, DatesDossiers& dossiers)
{
    dossiers.clear();
    const auto dater = [&] (const juce::File& d) { dossiers.push_back ({ d, d.getLastModificationTime().toMilliseconds() }); };
    std::vector<Preset> liste;
    for (auto& plugin : plugins)
    {
        const auto base = racine.getChildFile (plugin);
        dater (base);
        for (auto& f : base.findChildFiles (juce::File::findFilesAndDirectories, true))
        {
            if (f.isDirectory())
            {
                dater (f);
                continue;
            }
            if (! f.hasFileExtension ("xml"))
                continue;
            const auto parent = f.getParentDirectory();
            liste.push_back ({ f, plugin, parent == base ? juce::String() : parent.getRelativePathFrom (base).replaceCharacter ('\\', '/') });
        }
    }
    return liste;
}

inline const juce::StringArray& famillesAmpli() { static const juce::StringArray f { "Clean", "Crunch", "Rhythm", "Lead", "Acoustique" }; return f; }
inline const juce::StringArray& famillesEffet() { static const juce::StringArray f { "Reverb", "Delay", "Modulation", "Drive", "Compresseur" }; return f; }

// Ce qu'un preset utilise vraiment, lu dans son fichier.
struct Analyse { juce::String ampli; juce::StringArray effets; juce::int64 date = -1; }; // date du fichier lu

namespace detail
{
    struct Ampli { const char* nom; const char* famille; };

    // selectedAmp -> ampli, relevé sur les 3 030 presets : l'ordre du fichier ne suit aucune règle.
    inline Ampli ampliChoisi (const juce::String& type, int choix)
    {
        static const std::map<juce::String, std::vector<Ampli>> table {
            { "cory-x",      { { "funk", "Clean" }, { "clean", "Clean" }, { "snob", "Crunch" } } },
            { "mayer",       { { "vibroverb", "Clean" }, { "dumble", "Crunch" }, { "twoRock", "Clean" }, { "threeInOne", "Crunch" } } },
            { "asato-x",     { { "clean", "Clean" }, { "crunch", "Crunch" }, { "lead", "Lead" } } },
            { "misha-x",     { { "clean", "Clean" }, { "rhythm", "Rhythm" }, { "lead", "Lead" } } },
            { "nolly-x",     { { "clean", "Clean" }, { "crunch", "Crunch" }, { "rhythm", "Rhythm" }, { "lead", "Lead" } } },
            { "petrucci-x",  { { "piezo", "Acoustique" }, { "clean", "Clean" }, { "rhythm", "Rhythm" }, { "lead", "Lead" } } },
            { "rabea-x",     { { "clean", "Clean" }, { "crunch", "Crunch" }, { "lead", "Lead" } } },
            { "henson-x",    { { "acoustic", "Acoustique" }, { "rhythm", "Rhythm" }, { "lead", "Lead" } } },
            { "nameless-x",  { { "nameless", "Lead" } } },
            { "soldano-x",   { { "amp", "Lead" } } },
        };
        const auto plugin = table.find (type.toLowerCase());
        if (plugin == table.end() || ! juce::isPositiveAndBelow (choix, (int) plugin->second.size()))
            return { "", "" };
        return plugin->second[(size_t) choix];
    }

    inline juce::String familleEffet (const juce::String& nom, const juce::String& ampli)
    {
        static const std::map<juce::String, const char*> table {
            { "reverb", "Reverb" }, { "springReverb", "Reverb" }, { "wash", "Reverb" },
            { "delay", "Delay" }, { "postDelay", "Delay" }, { "preDelay", "Delay" }, { "aquapuss", "Delay" },
            { "chorus", "Modulation" }, { "chorus2", "Modulation" }, { "flanger", "Modulation" }, { "phaser", "Modulation" },
            { "mod", "Modulation" }, { "modulation", "Modulation" }, { "reverberato", "Modulation" },
            { "overdrive", "Drive" }, { "overdrive1", "Drive" }, { "overdrive2", "Drive" }, { "drive", "Drive" }, { "drive1", "Drive" },
            { "drive2", "Drive" }, { "dist", "Drive" }, { "fuzz", "Drive" }, { "boost", "Drive" }, { "bigRig", "Drive" }, { "tuber", "Drive" },
            { "centaur", "Drive" }, { "katana", "Drive" }, { "hexDrive", "Drive" }, { "grind", "Drive" }, { "midDist", "Drive" }, { "highDist", "Drive" },
            { "compressor", "Compresseur" }, { "comp", "Compresseur" }, { "lowComp", "Compresseur" },
        };
        if (const auto e = table.find (nom); e != table.end())
            return e->second;
        // Mayer a un compresseur par ampli : seul compte celui de l'ampli choisi.
        return ampli.isNotEmpty() && nom == ampli + "Compressor" ? "Compresseur" : "";
    }

    inline void releverEffets (const juce::ValueTree& noeud, const juce::String& ampli, juce::StringArray& effets)
    {
        if (noeud["sectionActive"].toString() == "false") // une section coupée garde ses effets marqués actifs
            return;
        for (int i = 0; i < noeud.getNumProperties(); ++i)
            if (const auto nom = noeud.getPropertyName (i).toString(); nom.endsWith ("Active") && noeud[noeud.getPropertyName (i)].toString() == "true")
                if (const auto famille = familleEffet (nom.dropLastCharacters (6), ampli); famille.isNotEmpty())
                    effets.addIfNotAlreadyThere (famille);
        for (const auto& enfant : noeud)
            releverEffets (enfant, ampli, effets);
    }

    inline juce::ValueTree chercher (const juce::ValueTree& noeud, const char* type)
    {
        for (const auto& enfant : noeud)
        {
            if (enfant.hasType (type)) return enfant;
            if (const auto trouve = chercher (enfant, type); trouve.isValid()) return trouve;
        }
        return {};
    }
}

inline Analyse analyser (const juce::MemoryBlock& fichier)
{
    const auto preset = juce::ValueTree::readFromData (fichier.getData(), fichier.getSize());
    const auto modele = preset.getChildWithName ("appModel");
    if (! modele.isValid())
        return {};
    Analyse a;
    const auto amplis = detail::chercher (modele, "ampParameters");
    const auto ampli = detail::ampliChoisi (preset.getType().toString(), modele["selectedAmp"].toString().getIntValue());
    if (amplis.isValid() && amplis["sectionActive"].toString() != "false")
        a.ampli = ampli.famille;
    detail::releverEffets (modele, ampli.nom, a.effets);
    return a;
}

// Rien si le fichier n'a pas changé depuis la date connue.
inline std::optional<Analyse> analyserSiChange (const juce::File& f, juce::int64 dateConnue)
{
    const auto date = f.getLastModificationTime().toMilliseconds();
    if (date == dateConnue)
        return {};
    juce::MemoryBlock donnees;
    if (f.getSize() < tailleMaxPreset)
        f.loadFileAsData (donnees);
    auto a = analyser (donnees);
    a.date = date;
    return a;
}

struct Filtres
{
    juce::StringArray plugins, amplis, effets;
    juce::String artiste;
    bool favoris = false, miens = false, usine = false;

    bool actif() const
    {
        return favoris || miens || usine || artiste.isNotEmpty() || ! (plugins.isEmpty() && amplis.isEmpty() && effets.isEmpty());
    }

    // Un des amplis choisis, mais tous les effets choisis. Un preset pas encore analysé est écarté par ces deux filtres.
    bool accepte (const Preset& p, const Analyse* a, const Favoris& listeFavoris) const
    {
        if (! plugins.isEmpty() && ! plugins.contains (p.plugin)) return false;
        if (artiste.isNotEmpty() && p.groupe() != artiste) return false;
        if (favoris && ! listeFavoris.contains (p.cle())) return false;
        if ((miens || usine) && ! (p.deLUtilisateur() ? miens : usine)) return false;
        if (! amplis.isEmpty() && (a == nullptr || ! amplis.contains (a->ampli))) return false;
        for (auto& e : effets)
            if (a == nullptr || ! a->effets.contains (e)) return false;
        return true;
    }
};

// Tous les mots cherchés doivent apparaître dans le nom, le plugin ou le dossier.
inline bool correspond (const Preset& p, const juce::String& recherche)
{
    if (recherche.isEmpty())
        return true;
    const auto texte = p.nom() + " " + p.plugin + " " + p.dossier;
    for (auto& mot : juce::StringArray::fromTokens (recherche, " ", ""))
        if (! texte.containsIgnoreCase (mot))
            return false;
    return true;
}

// Favoris, puis presets de l'utilisateur, puis usine ; ensuite par plugin, artiste (usine) et nom.
// Chaque clé n'est calculée qu'une fois : le faire à chaque comparaison figeait l'interface.
inline void trier (std::vector<Preset>::iterator debut, std::vector<Preset>::iterator fin, const Favoris& favoris)
{
    struct Cle { int rang; juce::String plugin, groupe, nom; Preset preset; };
    std::vector<Cle> cles;
    for (auto p = debut; p != fin; ++p)
    {
        const auto rang = favoris.contains (p->cle()) ? 0 : p->deLUtilisateur() ? 1 : 2;
        cles.push_back ({ rang, nomCourt (p->plugin), rang == 2 ? p->groupe() : juce::String(), p->nom(), *p });
    }
    std::sort (cles.begin(), cles.end(), [] (auto& a, auto& b)
    {
        if (a.rang != b.rang)
            return a.rang < b.rang;
        for (auto champ : { &Cle::plugin, &Cle::groupe })
            if (const auto c = a.*champ == b.*champ ? 0 : (a.*champ).compareNatural (b.*champ); c != 0)
                return c < 0;
        return a.nom.compareNatural (b.nom) < 0;
    });
    for (auto& c : cles)
        *debut++ = std::move (c.preset);
}

// Un réglage verrouillé dans le plugin (« inputLocked » pour « inputGain ») résiste au changement de preset.
inline bool estVerrouille (const juce::XmlElement& etat, const juce::String& nom)
{
    for (int i = 0; i < etat.getNumAttributes(); ++i)
        if (const auto& a = etat.getAttributeName (i); a.endsWith ("Locked") && etat.getAttributeValue (i) == "true"
                                                       && nom.startsWith (a.dropLastCharacters (6)))
            return true;
    return false;
}

inline void fusionner (juce::XmlElement& etat, const juce::ValueTree& preset)
{
    for (int i = 0; i < preset.getNumProperties(); ++i)
        if (const auto nom = preset.getPropertyName (i); ! estVerrouille (etat, nom.toString()))
            etat.setAttribute (nom, preset[nom].toString());

    for (const auto& enfant : preset)
        if (enfant.getType().toString() != "midiMap") // réglages du pédalier : propres au poste, pas au son
            if (auto* cible = etat.getChildByName (enfant.getType()))
                fusionner (*cible, enfant);
}

// État interne du plugin (appModel) contenu dans l'état VST3 rendu par l'hôte JUCE.
inline std::unique_ptr<juce::XmlElement> lireModele (const juce::XmlElement* hote, juce::MemoryBlock& interne)
{
    auto* composant = hote != nullptr ? hote->getChildByName ("IComponent") : nullptr;
    if (composant == nullptr || ! interne.fromBase64Encoding (composant->getAllSubText()) || interne.getSize() < 9)
        return {};
    auto xml = juce::AudioProcessor::getXmlFromBinary (interne.getData(), (int) interne.getSize());
    return xml != nullptr && xml->hasTagName ("appModel") ? std::move (xml) : nullptr;
}

// « presetChanged » (le « * » devant le nom) est sur le nœud preset, ou sur la racine chez Soldano et Fortin.
inline juce::XmlElement* porteurModifie (juce::XmlElement& modele)
{
    auto* sous = modele.getChildByName ("subModels");
    auto* preset = sous != nullptr ? sous->getChildByName ("preset") : nullptr;
    return preset != nullptr ? preset : &modele;
}

// Neural DSP désigne le preset affiché par le hachage JUCE du chemin de son fichier (0 : inconnu).
struct PresetAffiche { juce::int64 uid = 0; bool modifie = false; };

inline PresetAffiche presetAffiche (const juce::MemoryBlock& etatHote)
{
    juce::MemoryBlock interne;
    const auto xml = lireModele (juce::AudioProcessor::getXmlFromBinary (etatHote.getData(), (int) etatHote.getSize()).get(), interne);
    if (xml == nullptr)
        return {};
    return { xml->getStringAttribute ("presetUid").getLargeIntValue(), porteurModifie (*xml)->getStringAttribute ("presetChanged") == "true" };
}

// Applique « changement » à l'état interne du plugin et rend le nouvel état VST3 ; vide si le format n'est pas reconnu.
template <typename F>
juce::MemoryBlock modifierModele (const juce::MemoryBlock& etatHote, F&& changement)
{
    using juce::AudioProcessor;
    auto hote = AudioProcessor::getXmlFromBinary (etatHote.getData(), (int) etatHote.getSize());
    juce::MemoryBlock interne, nouveau, resultat;
    const auto xml = lireModele (hote.get(), interne);
    if (xml == nullptr)
        return {};
    changement (*xml);
    AudioProcessor::copyXmlToBinary (*xml, nouveau);

    // JUCE ajoute parfois des données privées après le XML : on les garde.
    const auto fin = (size_t) juce::ByteOrder::littleEndianInt (juce::addBytesToPointer (interne.getData(), 4)) + 9;
    if (fin < interne.getSize())
        nouveau.append (juce::addBytesToPointer (interne.getData(), fin), interne.getSize() - fin);

    auto* composant = hote->getChildByName ("IComponent");
    composant->deleteAllChildElements();
    composant->addTextElement (nouveau.toBase64Encoding());
    AudioProcessor::copyXmlToBinary (*hote, resultat);
    return resultat;
}

inline juce::MemoryBlock etatSansAsterisque (const juce::MemoryBlock& etatHote)
{
    return modifierModele (etatHote, [] (juce::XmlElement& xml) { porteurModifie (xml)->setAttribute ("presetChanged", "false"); });
}

// Reporte le preset dans l'état VST3 courant ; ce que le preset ne connaît pas (fenêtre, verrous) est conservé.
// Renvoie un bloc vide si l'un des deux formats n'est pas reconnu.
inline juce::MemoryBlock etatAvecPreset (const juce::MemoryBlock& etatHote, const juce::MemoryBlock& fichierPreset, juce::int64 uid)
{
    const auto modele = juce::ValueTree::readFromData (fichierPreset.getData(), fichierPreset.getSize()).getChildWithName ("appModel");
    if (! modele.isValid())
        return {};
    return modifierModele (etatHote, [&] (juce::XmlElement& xml)
    {
        fusionner (xml, modele);
        xml.setAttribute ("presetUid", juce::String (uid));
        porteurModifie (xml)->setAttribute ("presetChanged", "false");
    });
}
