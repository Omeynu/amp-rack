// À part : <windows.h> entre en conflit avec les noms de JUCE.
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <cstring>
#include <vector>

// Pixels BGRA de l'icône d'un .exe ou d'un .ico, telle que Windows l'affiche ; vide s'il n'y en a pas.
std::vector<unsigned char> lireIconeWindows (const wchar_t* exe, int cote)
{
    std::vector<unsigned char> pixels;
    HICON icone = nullptr;
    if (SHDefExtractIconW (exe, 0, 0, &icone, nullptr, (UINT) cote) != S_OK || icone == nullptr)
        return pixels;

    BITMAPINFO info {};
    info.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
    info.bmiHeader.biWidth = cote;
    info.bmiHeader.biHeight = -cote;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    if (HDC dc = CreateCompatibleDC (nullptr))
    {
        if (HBITMAP image = CreateDIBSection (dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0))
        {
            auto* ancien = SelectObject (dc, image);
            if (DrawIconEx (dc, 0, 0, icone, cote, cote, 0, nullptr, DI_NORMAL))
            {
                GdiFlush();
                const auto* debut = static_cast<unsigned char*> (bits);
                pixels.assign (debut, debut + (size_t) cote * (size_t) cote * 4);
            }
            SelectObject (dc, ancien);
            DeleteObject (image);
        }
        DeleteDC (dc);
    }
    DestroyIcon (icone);
    return pixels;
}

// Pixels BGRA d'une zone de la fenêtre, fenêtres enfants et rendu accéléré compris.
std::vector<unsigned char> capturerFenetre (void* poignee, int x, int y, int l, int h)
{
    const auto hwnd = static_cast<HWND> (poignee);
    std::vector<unsigned char> pixels;
    RECT client {};
    if (! GetClientRect (hwnd, &client) || x < 0 || y < 0 || l <= 0 || h <= 0 || x + l > client.right || y + h > client.bottom)
        return pixels;

    BITMAPINFO info {};
    info.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
    info.bmiHeader.biWidth = client.right;
    info.bmiHeader.biHeight = -client.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    if (HDC dc = CreateCompatibleDC (nullptr))
    {
        if (HBITMAP image = CreateDIBSection (dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0))
        {
            auto* ancien = SelectObject (dc, image);
            if (PrintWindow (hwnd, dc, PW_CLIENTONLY | 2 /* PW_RENDERFULLCONTENT */))
            {
                GdiFlush();
                pixels.resize ((size_t) l * (size_t) h * 4);
                for (int ligne = 0; ligne < h; ++ligne)
                    memcpy (pixels.data() + (size_t) ligne * (size_t) l * 4,
                            static_cast<unsigned char*> (bits) + ((size_t) (y + ligne) * (size_t) client.right + (size_t) x) * 4, (size_t) l * 4);
            }
            SelectObject (dc, ancien);
            DeleteObject (image);
        }
        DeleteDC (dc);
    }
    return pixels;
}
#endif
