#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Associe un message MIDI (contrôle, note ou programme) à une action de Rack.
class Pedalier : public juce::MidiInputCallback
{
public:
    // Gardées par numéro dans les réglages : toute nouvelle action va à la fin.
    enum Action { boucler, superposer, annuler, lireOuArreter, enregistrer, metronome, tap, presetPrecedent, presetSuivant, accordeur, couperSon, nombre };

    static juce::String nom (int a)
    {
        const char* noms[] { "Commencer ou finir une boucle", "Superposer sur la dernière boucle", "Annuler la dernière couche", "Lire ou arrêter les boucles",
                             "Enregistrer", "Métronome", "Tap tempo", "Preset précédent", "Preset suivant", "Ouvrir ou fermer l'accordeur", "Couper ou remettre le son" };
        return juce::String::fromUTF8 (noms[a]);
    }

    explicit Pedalier (juce::PropertiesFile& r) : reglages (r)
    {
        for (int a = 0; a < nombre; ++a)
            cles[a] = reglages.getIntValue ("midi." + juce::String (a), -1);
        for (auto& ligne : juce::StringArray::fromLines (reglages.getValue ("midi.presets")))
            if (const auto preset = ligne.fromFirstOccurrenceOf (" ", false, false); preset.isNotEmpty())
                presets[ligne.getIntValue()] = preset;
    }

    std::function<void (int)> surAction; // sur le fil de l'interface
    std::function<void (const juce::String&)> surPreset; // clé du preset rappelé par une pédale

    void apprendre (int action) { enApprentissage = action; }
    int apprentissage() const { return enApprentissage; }
    void oublier (int action) { poser (action, -1); }
    juce::String decrire (int action) const { return nomCle (cles[action]); }

    void apprendrePreset (const juce::String& preset) { presetAppris = preset; enApprentissage = nombre; }
    bool apprend (const juce::String& preset) const { return enApprentissage == nombre && presetAppris == preset; }

    void oublierPreset (const juce::String& preset)
    {
        std::erase_if (presets, [&] (auto& p) { return p.second == preset; });
        garderPresets();
    }

    juce::String decrirePreset (const juce::String& preset) const
    {
        const auto p = std::find_if (presets.begin(), presets.end(), [&] (auto& q) { return q.second == preset; });
        return nomCle (p == presets.end() ? -1 : p->first);
    }

    static juce::String nomCle (int c)
    {
        if (c < 0)
            return juce::String::fromUTF8 ("aucune pédale");
        const char* types[] { "CC ", "Note ", "Programme " };
        return types[juce::jmin (2, c >> 16)] + juce::String (c & 0x7f) + ", canal " + juce::String (((c >> 8) & 0xf) + 1);
    }

    // Type, canal et numéro en un entier ; -1 pour un message qui ne déclenche rien.
    static int cle (const juce::MidiMessage& m)
    {
        const auto composer = [&] (int type, int numero) { return (type << 16) | ((m.getChannel() - 1) << 8) | numero; };
        if (m.isController() && m.getControllerValue() >= 64) return composer (0, m.getControllerNumber());
        if (m.isNoteOn()) return composer (1, m.getNoteNumber());
        if (m.isProgramChange()) return composer (2, m.getProgramChangeNumber());
        return -1;
    }

    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        // Une pédale d'expression envoie une rafale de valeurs : seul compte le passage au-dessus de la moitié.
        if (m.isController())
        {
            auto& etat = enfonce[(size_t) (m.getChannel() - 1)][(size_t) m.getControllerNumber()];
            const auto haut = m.getControllerValue() >= 64;
            if (std::exchange (etat, haut) == haut)
                return;
        }
        const auto c = cle (m);
        if (c < 0)
            return;
        juce::MessageManager::callAsync ([ref = juce::WeakReference<Pedalier> (this), c]
        {
            if (ref == nullptr)
                return;
            ref->recevoir (c);
        });
    }

    // Sur le fil de l'interface : apprend la pédale, ou fait ce qu'elle commande.
    void recevoir (int c)
    {
        if (const auto a = enApprentissage.exchange (-1); a >= 0)
        {
            for (int autre = 0; autre < nombre; ++autre)
                if (cles[autre] == c)
                    poser (autre, -1); // une pédale, une action ou un preset
            presets.erase (c);
            if (a < nombre)
                poser (a, c);
            else
            {
                oublierPreset (presetAppris);
                presets[c] = presetAppris;
            }
            return garderPresets();
        }
        for (int a = 0; a < nombre; ++a)
            if (cles[a] == c && surAction)
                surAction (a);
        if (const auto p = presets.find (c); p != presets.end() && surPreset)
            surPreset (juce::String (p->second));
    }

private:
    void garderPresets()
    {
        juce::StringArray lignes;
        for (auto& [c, preset] : presets)
            lignes.add (juce::String (c) + " " + preset);
        reglages.setValue ("midi.presets", lignes.joinIntoString ("\n"));
    }

    void poser (int action, int c)
    {
        cles[action] = c;
        reglages.setValue ("midi." + juce::String (action), c);
    }

    juce::PropertiesFile& reglages;
    std::atomic<int> cles[nombre];
    std::atomic<int> enApprentissage { -1 }; // une action, ou « nombre » pour presetAppris
    std::map<int, juce::String> presets;     // message MIDI -> clé du preset
    juce::String presetAppris;
    std::array<std::array<bool, 128>, 16> enfonce {};
    JUCE_DECLARE_WEAK_REFERENCEABLE (Pedalier)
};
