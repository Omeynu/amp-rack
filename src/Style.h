#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>

// Couleurs du style choisi. Les surfaces peuvent être translucides : elles laissent voir le fond de Rack.
namespace couleurs
{
    enum Style { plugin, tolex, nuit, clair };

    inline juce::Colour fond, halo, barre, commandes, panneau, champ, texte, discret, eteint, choisi, surChoisi, etoileChoisie, accent, menu, bord;
    const juce::Colour sature { 0xffe5533d };

    inline void choisir (int style)
    {
        const auto poser = [] (std::initializer_list<juce::uint32> c)
        {
            auto* v = c.begin();
            for (auto* cible : { &fond, &halo, &barre, &commandes, &panneau, &champ, &texte, &discret, &eteint, &choisi, &surChoisi, &etoileChoisie, &accent, &menu, &bord })
                *cible = juce::Colour (*v++);
        };
        switch (style)
        {
            case tolex: return poser ({ 0xff1b130e, 0xff4a3524, 0xff120d0a, 0xff1f1712, 0xff1f1712, 0xff35281f, 0xfff3e9d8, 0xffb9a78f, 0xff8a7760, 0xffe9dcc3, 0xff241a12, 0xffa3560f, 0xffe39a3b, 0xff2a1f18, 0xff4a392c });
            case nuit:  return poser ({ 0xff0e1624, 0xff27406b, 0xff0a1019, 0xff121b2a, 0xff121b2a, 0xff1f2c42, 0xffe8eef8, 0xff93a4bf, 0xff687a9a, 0xff2b4c82, 0xffffffff, 0xffffd27a, 0xff6fb2ff, 0xff182338, 0xff2e3f5e });
            case clair: return poser ({ 0xffb9bec6, 0xffd6dae0, 0xfff4f4f2, 0xffe9eaeb, 0xffe9eaeb, 0xffffffff, 0xff1b1e23, 0xff5d646e, 0xff858c96, 0xff20242a, 0xffffffff, 0xffff8a5c, 0xffd9481c, 0xfffafafa, 0xffc3c8ce });
            default:    return poser ({ 0xff1a1a1c, 0xff34343a, 0x66000000, 0x33000000, 0x55000000, 0x1fffffff, 0xffffffff, 0xb8ffffff, 0x80ffffff, 0xebffffff, 0xff141414, 0xffa8620c, 0xffffb454, 0xff242426, 0xff4a4a4e });
        }
    }
}

// Tracés sur une grille de 18 x 18.
namespace icones
{
    inline constexpr auto etoile    = "M9 2l2.2 4.6 5 .7-3.6 3.5.9 5L9 13.4 4.5 15.8l.9-5L1.8 7.3l5-.7z";
    inline constexpr auto loupe     = "M13 8a5 5 0 1 1-10 0a5 5 0 1 1 10 0M12 12l4 4";
    inline constexpr auto filtre    = "M2 5h14M5 9h8M7.5 13h3";
    inline constexpr auto bas       = "M4 7l5 5 5-5";
    inline constexpr auto droite    = "M7 4l5 5-5 5";
    inline constexpr auto precedent = "M15 9H3m5-5L3 9l5 5";
    inline constexpr auto suivant   = "M3 9h12m-5-5l5 5-5 5";
    inline constexpr auto son       = "M2 7v4h3l4 3V4L5 7zM12 6.5q2 2.5 0 5M14 4.5q3.5 4.5 0 9";
    inline constexpr auto muet      = "M2 7v4h3l4 3V4L5 7zM12 7l4 4M16 7l-4 4";
    inline constexpr auto audio     = "M3 5h5m4 0h3M3 13h2m4 0h6M12 5a2 2 0 1 1-4 0a2 2 0 1 1 4 0M9 13a2 2 0 1 1-4 0a2 2 0 1 1 4 0";
    inline constexpr auto affichage = "M3.5 3h11a1.5 1.5 0 0 1 1.5 1.5v9a1.5 1.5 0 0 1-1.5 1.5h-11A1.5 1.5 0 0 1 2 13.5v-9A1.5 1.5 0 0 1 3.5 3zM7 3v12M7 7h9";
    inline constexpr auto liste     = "M3 4h12M3 9h12M3 14h8";
    inline constexpr auto pleinEcran = "M3 7V3h4M11 3h4v4M15 11v4h-4M7 15H3v-4";
    inline constexpr auto studio    = "M3 6l6-3 6 3-6 3zM3 9.5l6 3 6-3M3 13l6 3 6-3";
    inline constexpr auto accordeur = "M6 2v6a3 3 0 0 0 6 0V2M9 11v5";
    inline constexpr auto croix     = "M5 5l8 8M13 5l-8 8";

    inline void dessiner (juce::Graphics& g, const char* trace, juce::Rectangle<float> zone, juce::Colour couleur, bool plein = false)
    {
        const auto cote = juce::jmin (zone.getWidth(), zone.getHeight());
        const auto place = zone.withSizeKeepingCentre (cote, cote);
        const auto t = juce::AffineTransform::scale (cote / 18.0f).translated (place.getX(), place.getY());
        const auto chemin = juce::Drawable::parseSVGPath (trace);
        g.setColour (couleur);
        if (plein)
            g.fillPath (chemin, t);
        g.strokePath (chemin, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
    }
}

inline juce::Font police (float taille, bool appuyee = false)
{
    return juce::Font (juce::FontOptions().withPointHeight (taille * 0.87f).withStyle (appuyee ? "Medium" : "Regular"));
}

inline int largeurTexte (const juce::Font& f, const juce::String& t)
{
    return (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, t));
}

struct Style : juce::LookAndFeel_V4
{
    Style() { reprendre(); }

    // À rappeler après couleurs::choisir.
    void reprendre()
    {
        using namespace juce;
        const auto vide = Colours::transparentBlack;
        for (auto [id, couleur] : std::initializer_list<std::pair<int, Colour>> {
                 { ResizableWindow::backgroundColourId, couleurs::fond },
                 { TextButton::buttonColourId, couleurs::champ }, { TextButton::textColourOffId, couleurs::texte }, { TextButton::textColourOnId, couleurs::texte },
                 { TextEditor::backgroundColourId, vide }, { TextEditor::textColourId, couleurs::texte }, { TextEditor::outlineColourId, vide },
                 { TextEditor::focusedOutlineColourId, couleurs::discret }, { TextEditor::highlightColourId, couleurs::accent.withAlpha (0.4f) },
                 { TextEditor::highlightedTextColourId, couleurs::texte }, { CaretComponent::caretColourId, couleurs::texte },
                 { ComboBox::backgroundColourId, couleurs::champ }, { ComboBox::textColourId, couleurs::texte }, { ComboBox::outlineColourId, vide },
                 { Label::textColourId, couleurs::texte }, { ListBox::backgroundColourId, vide }, { ScrollBar::thumbColourId, couleurs::eteint },
                 { PopupMenu::backgroundColourId, couleurs::menu }, { PopupMenu::textColourId, couleurs::texte }, { PopupMenu::headerTextColourId, couleurs::discret },
                 { PopupMenu::highlightedBackgroundColourId, couleurs::choisi.withAlpha (1.0f) }, { PopupMenu::highlightedTextColourId, couleurs::surChoisi },
                 { TooltipWindow::backgroundColourId, couleurs::menu }, { TooltipWindow::textColourId, couleurs::texte }, { TooltipWindow::outlineColourId, couleurs::bord },
                 { AlertWindow::backgroundColourId, couleurs::menu }, { AlertWindow::textColourId, couleurs::texte }, { AlertWindow::outlineColourId, couleurs::bord } })
            setColour (id, couleur);
    }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        if (f.getTypefaceName() != juce::Font::getDefaultSansSerifFontName())
            return LookAndFeel_V4::getTypefaceForFont (f);
        return f.isBold() || f.getTypefaceStyle() == "Medium" ? medium : regular;
    }

    // Liste déroulante d'un Archetype : aplat gris, coins de 5 px, chevron à droite.
    void drawComboBox (juce::Graphics& g, int l, int h, bool, int, int, int, int, juce::ComboBox& c) override
    {
        g.setColour (couleurs::champ);
        g.fillRoundedRectangle (0, 0, (float) l, (float) h, 8.0f);
        if (c.hasKeyboardFocus (true))
        {
            g.setColour (couleurs::texte);
            g.drawRoundedRectangle (0.5f, 0.5f, (float) l - 1, (float) h - 1, 8.0f, 1.0f);
        }
        icones::dessiner (g, icones::bas, { (float) l - 32, (float) h / 2 - 8, 16, 16 }, couleurs::discret.withMultipliedAlpha (c.isEnabled() ? 1.0f : 0.4f));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return police (15.0f); }
    juce::Font getPopupMenuFont() override { return police (15.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return police (15.0f, true); }

    void positionComboBoxText (juce::ComboBox& c, juce::Label& texte) override
    {
        texte.setBounds (10, 0, c.getWidth() - 46, c.getHeight());
        texte.setFont (police (15.0f));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool survol, bool) override
    {
        g.setColour (survol ? couleurs::champ.overlaidWith (couleurs::texte.withAlpha (0.1f)) : couleurs::champ);
        g.fillRoundedRectangle (b.getLocalBounds().toFloat(), 8.0f);
        if (b.hasKeyboardFocus (true))
        {
            g.setColour (couleurs::texte);
            g.drawRoundedRectangle (b.getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
        }
    }

    void fillTextEditorBackground (juce::Graphics& g, int l, int h, juce::TextEditor&) override
    {
        g.setColour (couleurs::champ);
        g.fillRoundedRectangle (0, 0, (float) l, (float) h, 8.0f);
    }

    void drawTextEditorOutline (juce::Graphics& g, int l, int h, juce::TextEditor& e) override
    {
        if (e.hasKeyboardFocus (true))
        {
            g.setColour (couleurs::discret);
            g.drawRoundedRectangle (0.5f, 0.5f, (float) l - 1, (float) h - 1, 8.0f, 1.0f);
        }
    }

    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& contour, juce::Image&) override
    {
        g.setColour (couleurs::menu);
        g.fillPath (contour);
        g.setColour (couleurs::bord);
        g.strokePath (contour, juce::PathStrokeType (1.0f));
    }

    juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexSansRegular_ttf, BinaryData::IBMPlexSansRegular_ttfSize),
                        medium  = juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexSansMedium_ttf, BinaryData::IBMPlexSansMedium_ttfSize);
};

// Bouton plat : icône, texte ou les deux. Sans texte, son nom sert d'infobulle et de nom accessible.
class BoutonIcone : public juce::Button
{
public:
    BoutonIcone (const char* trace, const juce::String& nom, bool avecTexte = true, bool avecFond = false)
        : juce::Button (nom), icone (trace), texte (avecTexte), fond (avecFond)
    {
        setButtonText (nom);
        if (! avecTexte)
            setTooltip (nom);
    }

    void changer (const char* trace, const juce::String& nom) { icone = trace; setButtonText (nom); setTitle (nom); repaint(); }
    int largeur() const { return texte ? 18 + 7 + largeurTexte (police (15.0f, true), getButtonText()) + 20 : 34; }

    void paintButton (juce::Graphics& g, bool survol, bool) override
    {
        if (fond || survol)
        {
            g.setColour (fond && survol ? couleurs::champ.overlaidWith (couleurs::texte.withAlpha (0.1f)) : couleurs::champ);
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        }
        const auto couleur = teinte.value_or (couleurs::texte).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f);
        auto zone = getLocalBounds();
        if (texte)
            zone.removeFromLeft (10);
        icones::dessiner (g, icone, (texte ? zone.removeFromLeft (18) : zone).withSizeKeepingCentre (18, 18).toFloat(), couleur);
        if (texte)
        {
            zone.removeFromLeft (7);
            g.setFont (police (15.0f, true));
            g.drawText (getButtonText(), zone, juce::Justification::centredLeft);
        }
        if (hasKeyboardFocus (true))
        {
            g.setColour (couleurs::texte);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
        }
    }

    std::optional<juce::Colour> teinte; // sinon la couleur du texte

private:
    const char* icone;
    bool texte, fond;
};

// Pastille de filtre ; « croix » la montre comme retirable.
class Pastille : public juce::Button
{
public:
    Pastille (const juce::String& nom, bool avecCroix = false) : juce::Button (nom), croix (avecCroix) { setButtonText (nom); }
    int largeur() const { return largeurTexte (police (14.0f), getButtonText()) + (croix ? 38 : 22); }

    void paintButton (juce::Graphics& g, bool survol, bool) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.75f);
        const auto choisi = getToggleState();
        g.setColour (choisi ? couleurs::choisi : survol ? couleurs::champ : juce::Colours::transparentBlack);
        g.fillRoundedRectangle (r, r.getHeight() / 2);
        g.setColour (hasKeyboardFocus (true) ? couleurs::texte : couleurs::eteint);
        g.drawRoundedRectangle (r, r.getHeight() / 2, hasKeyboardFocus (true) ? 2.0f : 1.0f);
        auto zone = getLocalBounds().reduced (10, 0);
        if (croix)
            icones::dessiner (g, icones::croix, zone.removeFromRight (13).toFloat(), couleurs::texte);
        g.setColour (choisi ? couleurs::surChoisi : couleurs::texte);
        g.setFont (police (14.0f));
        g.drawText (getButtonText(), zone, croix ? juce::Justification::centredLeft : juce::Justification::centred);
    }

private:
    bool croix;
};

// Range des pastilles à la ligne ; renvoie la hauteur occupée.
template <typename Pastilles>
int couler (Pastilles& pastilles, juce::Rectangle<int> zone)
{
    constexpr int h = 26, ecart = 6;
    int x = 0, y = 0;
    for (auto& p : pastilles)
    {
        const auto l = juce::jmin (p->largeur(), zone.getWidth());
        if (x > 0 && x + l > zone.getWidth()) { x = 0; y += h + ecart; }
        p->setBounds (zone.getX() + x, zone.getY() + y, l, h);
        x += l + ecart;
    }
    return pastilles.empty() ? 0 : y + h;
}
