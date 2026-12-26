#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Associe un message MIDI (contrôle, note ou programme) à une action de Rack.
class Pedalier : public juce::MidiInputCallback
{
public:
    enum Action { boucler, superposer, annuler, lireOuArreter, enregistrer, metronome, tap, presetPrecedent, presetSuivant, nombre };

    static juce::String nom (int a)
    {
        const char* noms[] { "Commencer ou finir une boucle", "Superposer sur la dernière boucle", "Annuler la dernière couche", "Lire ou arrêter les boucles",
                             "Enregistrer", "Métronome", "Tap tempo", "Preset précédent", "Preset suivant" };
        return juce::String::fromUTF8 (noms[a]);
    }

    explicit Pedalier (juce::PropertiesFile& r) : reglages (r)
    {
        for (int a = 0; a < nombre; ++a)
            cles[a] = reglages.getIntValue ("midi." + juce::String (a), -1);
    }

    std::function<void (int)> surAction; // sur le fil de l'interface
    std::function<void()> surAppris;

    void apprendre (int action) { enApprentissage = action; }
    int apprentissage() const { return enApprentissage; }
    void oublier (int action) { poser (action, -1); }

    juce::String decrire (int action) const
    {
        const auto c = cles[action].load();
        if (c < 0)
            return juce::String::fromUTF8 ("aucune pédale");
        const char* types[] { "CC ", "Note ", "Programme " };
        return types[c >> 16] + juce::String (c & 0x7f) + ", canal " + juce::String (((c >> 8) & 0xf) + 1);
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
            if (const auto a = ref->enApprentissage.exchange (-1); a >= 0)
            {
                for (int autre = 0; autre < nombre; ++autre)
                    if (ref->cles[autre] == c)
                        ref->poser (autre, -1); // une pédale, une action
                ref->poser (a, c);
                if (ref->surAppris) ref->surAppris();
                return;
            }
            for (int a = 0; a < nombre; ++a)
                if (ref->cles[a] == c && ref->surAction)
                    ref->surAction (a);
        });
    }

private:
    void poser (int action, int c)
    {
        cles[action] = c;
        reglages.setValue ("midi." + juce::String (action), c);
    }

    juce::PropertiesFile& reglages;
    std::atomic<int> cles[nombre];
    std::atomic<int> enApprentissage { -1 };
    std::array<std::array<bool, 128>, 16> enfonce {};
    JUCE_DECLARE_WEAK_REFERENCEABLE (Pedalier)
};
