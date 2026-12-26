#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

#if JUCE_WINDOWS
std::vector<unsigned char> lireIconeWindows (const wchar_t* exe, int cote);
#endif

// Retire la marge transparente, différente d'une icône à l'autre.
inline juce::Image rogner (const juce::Image& image)
{
    juce::Rectangle<int> utile;
    const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            if (pixels.getPixelColour (x, y).getAlpha() > 20)
                utile = utile.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : utile.getUnion ({ x, y, 1, 1 });
    return utile.isEmpty() ? juce::Image() : image.getClippedImage (utile);
}

// 128 pixels suffisent à la plus grande taille affichée (40), même sur un écran à 300 % ; 256 prennent quatre fois plus de mémoire.
inline juce::Image reduire (const juce::Image& image)
{
    const auto cote = juce::jmax (image.getWidth(), image.getHeight());
    return cote <= 128 ? image : image.rescaled (juce::jmax (1, image.getWidth() * 128 / cote), juce::jmax (1, image.getHeight() * 128 / cote), juce::Graphics::highResamplingQuality);
}

// Icône du plugin telle que Windows l'affiche ; image nulle si elle n'existe pas.
inline juce::Image iconePlugin (const juce::String& plugin)
{
   #if JUCE_WINDOWS
    constexpr int cote = 256;
    const auto dossier = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Neural DSP").getChildFile (plugin);
    std::vector<unsigned char> bgra;
    for (auto* extension : { ".exe", ".ico" }) // Mantra n'a pas d'appli autonome, seulement un .ico
        if (const auto f = dossier.getChildFile (plugin + extension); bgra.empty() && f.existsAsFile())
            bgra = lireIconeWindows (f.getFullPathName().toWideCharPointer(), cote);
    if (bgra.empty())
        return {};
    juce::Image image (juce::Image::ARGB, cote, cote, true);
    {
        juce::Image::BitmapData d (image, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < cote; ++y)
            for (int x = 0; x < cote; ++x)
            {
                const auto* p = bgra.data() + (size_t) (y * cote + x) * 4;
                d.setPixelColour (x, y, juce::Colour (juce::PixelARGB (p[3], p[2], p[1], p[0]))); // déjà prémultiplié
            }
    }
    return reduire (rogner (image));
   #elif defined (RACK_DOSSIER_PRESETS)
    const auto image = juce::ImageFileFormat::loadFrom (juce::File (RACK_DOSSIER_PRESETS).getChildFile (plugin + ".png"));
    return image.isValid() ? reduire (rogner (image)) : image;
   #else
    juce::ignoreUnused (plugin);
    return {};
   #endif
}

// Remplace le cadre violet des icônes Neural DSP par une teinte du style, en gardant le dessin blanc.
inline juce::Image recolorer (const juce::Image& image, juce::Colour cadre)
{
    if (! image.isValid())
        return image;
    auto copie = image.createCopy();
    juce::Image::BitmapData pixels (copie, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < copie.getHeight(); ++y)
        for (int x = 0; x < copie.getWidth(); ++x)
        {
            const auto c = pixels.getPixelColour (x, y);
            if (const auto h = c.getHue(); c.getAlpha() > 0 && h > 0.62f && h < 0.80f && c.getSaturation() > 0.25f)
                pixels.setPixelColour (x, y, c.interpolatedWith (cadre.withAlpha (c.getAlpha()), juce::jmin (1.0f, (c.getSaturation() - 0.25f) * 4.0f)));
        }
    return copie;
}

// Fond d'ambiance : l'image du plugin réduite à quelques pixels, adoucie, puis assombrie pour garder le texte lisible.
inline juce::Image ambiance (const juce::Image& plugin)
{
    if (! plugin.isValid())
        return {};
    auto petit = plugin.rescaled (24, 15, juce::Graphics::highResamplingQuality).convertedToFormat (juce::Image::ARGB);
    juce::ImageConvolutionKernel flou (5);
    flou.createGaussianBlur (1.6f);
    flou.applyToImage (petit, petit.createCopy(), petit.getBounds());
    juce::Image::BitmapData pixels (petit, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < petit.getHeight(); ++y)
        for (int x = 0; x < petit.getWidth(); ++x)
        {
            const auto c = pixels.getPixelColour (x, y);
            const auto lumiere = c.getPerceivedBrightness();
            pixels.setPixelColour (x, y, c.withMultipliedSaturation (1.5f).withMultipliedBrightness (lumiere > 0.34f ? 0.34f / lumiere : 1.0f).withAlpha (1.0f));
        }
    return petit;
}

// Image de la fenêtre native d'un plugin : JUCE ne voit pas son contenu.
#if JUCE_WINDOWS
std::vector<unsigned char> capturerFenetre (void* hwnd, int x, int y, int l, int h);
#endif

inline juce::Image capturerPlugin (juce::Component& editeur)
{
   #if JUCE_WINDOWS
    auto* pair = editeur.getPeer();
    if (pair == nullptr || pair->isMinimised())
        return {};
    const auto echelle = pair->getPlatformScaleFactor();
    const auto zone = (pair->getComponent().getLocalArea (&editeur, editeur.getLocalBounds()).toDouble() * echelle).toNearestInt();
    const auto bgra = zone.isEmpty() ? std::vector<unsigned char>() : capturerFenetre (pair->getNativeHandle(), zone.getX(), zone.getY(), zone.getWidth(), zone.getHeight());
    if (bgra.empty())
        return {};
    juce::Image image (juce::Image::RGB, zone.getWidth(), zone.getHeight(), false);
    juce::Image::BitmapData d (image, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
        {
            const auto* p = bgra.data() + ((size_t) y * (size_t) image.getWidth() + (size_t) x) * 4;
            d.setPixelColour (x, y, juce::Colour (p[2], p[1], p[0]));
        }
    return image;
   #else
    return editeur.createComponentSnapshot (editeur.getLocalBounds());
   #endif
}
