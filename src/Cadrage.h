#pragma once
#include <juce_graphics/juce_graphics.h>

// Taille de la fenêtre pour que le plugin remplisse sa place. Des bandes n'apparaissent que si l'écran ou la taille minimale l'imposent.
struct Cadrage
{
    using Taille = juce::Point<int>;

    Taille minimum, maximum;
    double ratio;                  // largeur / hauteur du plugin
    int cote, base;                // place prise à côté du plugin ; au-dessus et en dessous, hors studio
    int barre = 0, complet = 0;    // hauteur du studio, sans puis avec toutes ses boucles
    int plancher = 400;            // en deçà, le studio cède de la place au plugin

    // À la largeur minimale aussi, le plugin remplit sa place, si l'écran est assez haut.
    Cadrage caler() const
    {
        auto c = *this;
        c.plancher = juce::jmax (plancher, juce::jmin (juce::roundToInt ((minimum.x - cote) / ratio), maximum.y - base - barre));
        c.minimum.y = juce::jmax (minimum.y, base + barre + c.plancher);
        return c;
    }

    // Hauteur laissée au plugin dans une fenêtre haute de h.
    int pluginPour (int h) const { return h - base - juce::jlimit (barre, complet, h - base - plancher); }

    // Fenêtre pour un plugin haut de p ; à la hauteur minimale, plusieurs conviennent : on garde la plus proche de h.
    int fenetrePour (int p, int h) const
    {
        return p > plancher ? base + complet + p : juce::jlimit (base + barre + plancher, base + complet + plancher, h);
    }

    // Un bord ou un coin est tiré jusqu'à « voulue ».
    Taille tirer (Taille voulue, bool enLargeur, bool enHauteur) const
    {
        const Taille t (juce::jmax (minimum.x, voulue.x), juce::jmax (minimum.y, voulue.y));
        const auto l = t.x - cote, h = pluginPour (t.y);
        if (enLargeur && (! enHauteur || l >= h * ratio)) // la hauteur suit
            return { t.x, juce::jlimit (minimum.y, juce::jmax (minimum.y, maximum.y), fenetrePour (juce::roundToInt (l / ratio), t.y)) };
        return { juce::jlimit (minimum.x, juce::jmax (minimum.x, maximum.x), cote + juce::roundToInt (h * ratio)), t.y };
    }

    // Autour d'un plugin haut de p, réduit si l'écran est trop petit.
    Taille epouser (int p) const
    {
        const auto place = juce::jmax (plancher, pluginPour (maximum.y));
        const auto l = juce::jmax (minimum.x - cote, juce::jmin (maximum.x - cote, juce::roundToInt (juce::jmin (p, place) * ratio)));
        const auto h = juce::jmin (place, juce::roundToInt (l / ratio));
        return { cote + l, juce::jmax (minimum.y, juce::jmin (juce::jmax (minimum.y, maximum.y), fenetrePour (h, maximum.y))) };
    }
};
