#pragma once
#include "Plugins.h"
#include "Presets.h"
#include "Style.h"

// Contenu de la bulle « Filtres ». Chaque choix s'applique aussitôt.
class VueFiltres : public juce::Component
{
public:
    VueFiltres (Filtres& f, juce::StringArray lesPlugins, std::function<juce::StringArray()> lesArtistes, std::function<void()> change)
        : filtres (f), plugins (std::move (lesPlugins)), artistes (std::move (lesArtistes)), surChange (std::move (change))
    {
        groupe (0, famillesAmpli(), filtres.amplis);
        groupe (1, famillesEffet(), filtres.effets);
        origine ("Favoris", filtres.favoris);
        origine ("Mes presets", filtres.miens);
        origine ("Usine", filtres.usine);

        for (auto* b : { &plugin, &artiste })
            addAndMakeVisible (b);
        plugin.onClick = [this] { choisirPlugins(); };
        artiste.onClick = [this] { choisirArtiste(); };
        nommer();
        setSize (330, 100);
        setSize (330, disposer());
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (couleurs::texte);
        g.setFont (police (14.0f, true));
        for (auto& [y, titre] : titres)
            g.drawText (titre, 14, y, getWidth() - 28, 20, juce::Justification::centredLeft);
    }

private:
    using Groupe = std::vector<std::unique_ptr<Pastille>>;

    void groupe (size_t n, const juce::StringArray& noms, juce::StringArray& choisis)
    {
        for (auto& nom : noms)
        {
            auto* p = groupes[n].emplace_back (std::make_unique<Pastille> (nom)).get();
            p->setClickingTogglesState (true);
            p->setToggleState (choisis.contains (nom), juce::dontSendNotification);
            p->onClick = [this, p, nom, &choisis]
            {
                if (p->getToggleState()) choisis.addIfNotAlreadyThere (nom); else choisis.removeString (nom);
                surChange();
            };
            addAndMakeVisible (p);
        }
    }

    void origine (const juce::String& nom, bool& valeur)
    {
        auto* p = groupes[2].emplace_back (std::make_unique<Pastille> (nom)).get();
        p->setClickingTogglesState (true);
        p->setToggleState (valeur, juce::dontSendNotification);
        p->onClick = [this, p, &valeur] { valeur = p->getToggleState(); surChange(); };
        addAndMakeVisible (p);
    }

    int disposer()
    {
        const char* noms[] { "Ampli", "Effets actifs", "Origine", "Plugin et artiste" };
        int y = 12;
        for (size_t n = 0; n < 4; ++n)
        {
            titres.push_back ({ y, noms[n] });
            y += 26;
            if (n < 3)
                y += couler (groupes[n], { 14, y, getWidth() - 28, 0 }) + 12;
        }
        const auto l = (getWidth() - 36) / 2;
        plugin.setBounds (14, y, l, 32);
        artiste.setBounds (22 + l, y, l, 32);
        return y + 46;
    }

    void nommer()
    {
        plugin.setButtonText (filtres.plugins.isEmpty() ? "Tous les plugins" : filtres.plugins.size() == 1 ? nomCourt (filtres.plugins[0]) : juce::String (filtres.plugins.size()) + " plugins");
        artiste.setButtonText (filtres.artiste.isEmpty() ? "Tous les artistes" : filtres.artiste);
    }

    void choisirPlugins()
    {
        juce::PopupMenu menu;
        const auto ajouter = [&] (const juce::String& texte, bool coche, std::function<void()> action)
        {
            menu.addItem (texte, true, coche, [moi = SafePointer<VueFiltres> (this), action]
            {
                if (moi == nullptr) return;
                action();
                moi->filtres.artiste.clear(); // les artistes proposés dépendent des plugins
                moi->nommer();
                moi->surChange();
            });
        };
        ajouter ("Tous les plugins", filtres.plugins.isEmpty(), [this] { filtres.plugins.clear(); });
        menu.addSeparator();
        for (auto& p : plugins)
            ajouter (nomCourt (p), filtres.plugins.contains (p), [this, p]
            {
                if (filtres.plugins.contains (p)) filtres.plugins.removeString (p); else filtres.plugins.add (p);
            });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (plugin));
    }

    void choisirArtiste()
    {
        juce::PopupMenu menu;
        const auto ajouter = [&] (const juce::String& texte, const juce::String& valeur)
        {
            menu.addItem (texte, true, filtres.artiste == valeur, [moi = SafePointer<VueFiltres> (this), valeur]
            {
                if (moi == nullptr) return;
                moi->filtres.artiste = valeur;
                moi->nommer();
                moi->surChange();
            });
        };
        ajouter ("Tous les artistes", {});
        menu.addSeparator();
        for (auto& a : artistes())
            ajouter (a, a);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (artiste));
    }

    Filtres& filtres;
    juce::StringArray plugins;
    std::function<juce::StringArray()> artistes;
    std::function<void()> surChange;
    Groupe groupes[3];
    std::vector<std::pair<int, juce::String>> titres;
    juce::TextButton plugin, artiste;
};
