#pragma once
#include "Layout.h"
#include "BinaryData.h"
#include "ArtRef.h"
#include <array>
#include <cmath>
#include <vector>

// Facade recolorable : deux rendus 3D neutres (matieres blanches W, matieres noires B), couleur = B + teinte x (W - B)
enum Element { eShell, eKeys, eBtnKey, eBtnSound, eBtnMode, eStick, eInk, eLed, eScreen, numElements };
inline const char* const elementNames[numElements] = { "Shell","Chord keys","KEY button","SOUND button","MODE button","Joystick","Labels","Lights","Screen text" };
struct Skin { const char* id; const char* name; juce::uint32 c[numElements]; };
inline const std::array<Skin, 6>& factorySkins()
{
    static const std::array<Skin, 6> s {{
        { "ink",   "Ink",   { 0xff2b3a5e, 0xffb9c3d1, 0xff3fbfba, 0xffa276dc, 0xffe8674c, 0xfff06a4c, 0xffdfe7f2, 0xff55f0dc, 0xfff3ead8 } },
        { "noir",  "Noir",  { 0xff2c2c2f, 0xff47474b, 0xff8b8b90, 0xff9c2b30, 0xffcc2c30, 0xffd82c31, 0xffd9d9dc, 0xffff3b36, 0xfff3ead8 } },
        { "brick", "Brick", { 0xffa8472f, 0xff353437, 0xffeadfc8, 0xffe39a48, 0xff2f7f86, 0xffeadfc8, 0xfffbeadb, 0xffffc861, 0xfff3ead8 } },
        { "ivory", "Ivory", { 0xffd9d0be, 0xff3a3b40, 0xff6f8fa8, 0xffd9a441, 0xffc4553d, 0xffc4553d, 0xff2a2723, 0xffd8620c, 0xfff3ead8 } },
        { "lilac", "Lilac", { 0xff9a86b8, 0xffe9e2ee, 0xff6fd0c5, 0xfff2b84b, 0xffee6f8e, 0xfff2b84b, 0xfffbf6ff, 0xfffff07a, 0xfff3ead8 } },
        { "olive", "Olive", { 0xff5a6142, 0xffdcd3b4, 0xffc98f3a, 0xff8fa05a, 0xffb84a34, 0xffc98f3a, 0xfff0ead2, 0xffffb347, 0xfff3ead8 } } }};
    return s;
}

class Art
{
public:
    Art()
    {
        for (int i = 0; i < 256; ++i) { const float x = (float) i / 255.0f; lin[i] = x <= 0.04045f ? x / 12.92f : std::pow ((x + 0.055f) / 1.055f, 2.4f); }
        for (int i = 0; i < 4096; ++i)
        {
            float x = (float) i / 4095.0f * 1.6f; if (x > 0.7f) x = 0.7f + 0.3f * (1.0f - std::exp (-(x - 0.7f) / 0.3f));        // hautes lumieres adoucies
            srgb[i] = (juce::uint8) juce::jlimit (0, 255, (int) std::lround (255.0f * (x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow (x, 1.0f / 2.4f) - 0.055f)));
        }
        upW = load (BinaryData::up_W_jpg, BinaryData::up_W_jpgSize); upB = load (BinaryData::up_B_jpg, BinaryData::up_B_jpgSize); dnW = load (BinaryData::dn_W_jpg, BinaryData::dn_W_jpgSize); dnB = load (BinaryData::dn_B_jpg, BinaryData::dn_B_jpgSize);
        stW = load (BinaryData::stick_W_jpg, BinaryData::stick_W_jpgSize); stB = load (BinaryData::stick_B_jpg, BinaryData::stick_B_jpgSize); wh = load (BinaryData::wheel_jpg, BinaryData::wheel_jpgSize);
    }
    // facade complete (touches relachees), zone des touches enfoncees, planche du joystick
    void tint (const juce::Colour* c, juce::Image& up, juce::Image& dn, juce::Image& st, juce::Image& wheelOut) const
    {
        up = run (upW, upB, c, 0, 0, false); dn = run (dnW, dnB, c, (int) L::keysBox.getX(), (int) L::keysBox.getY(), false); st = run (stW, stB, c, 0, 0, true);
        if (wheelOut.isNull()) { const juce::Colour k[numElements] {}; wheelOut = run (wh, wh, k, 0, 0, true); }
    }
    float ref[7] = { ART_REF }, gainB = ART_GAIN_B;
private:
    static juce::Image load (const void* d, int n) { return juce::ImageFileFormat::loadFrom (d, (size_t) n).convertedToFormat (juce::Image::RGB); }
    // matiere de chaque pixel d'une ligne : coque, touches et boutons (rectangles arrondis)
    static void regions (std::vector<juce::uint8>& row, int ox, int y)
    {
        std::fill (row.begin(), row.end(), (juce::uint8) eShell);
        auto span = [&] (L::R r, int e)
        {
            const float yy = (float) y + 0.5f, rad = 50; if (yy < r.getY() || yy >= r.getBottom()) return;
            const float d = juce::jmax (0.0f, r.getY() + rad - yy, yy - (r.getBottom() - rad)), in = d > 0 ? rad - std::sqrt (juce::jmax (0.0f, rad * rad - d * d)) : 0.0f;
            for (int x = juce::jmax (0, (int) std::ceil (r.getX() + in) - ox); x < juce::jmin ((int) row.size(), (int) (r.getRight() - in) - ox); ++x) row[(size_t) x] = (juce::uint8) e;
        };
        for (int k = 0; k < 7; ++k) span (L::key (k), eKeys);
        for (int i = 0; i < 3; ++i) span (L::fn (i), eBtnKey + i);
    }
    juce::Image run (const juce::Image& w, const juce::Image& b, const juce::Colour* col, int ox, int oy, bool stick) const
    {
        const int W = w.getWidth(), H = w.getHeight(); juce::Image out (juce::Image::RGB, W, H, false); float t[numElements][3], g[256];
        for (int e = 0; e < 6; ++e) { const float k = 1.0f / ref[e]; t[e][0] = lin[col[e].getRed()] * k; t[e][1] = lin[col[e].getGreen()] * k; t[e][2] = lin[col[e].getBlue()] * k; } for (int i = 0; i < 256; ++i) g[i] = lin[i] * gainB;
        const juce::Image::BitmapData iw (w, juce::Image::BitmapData::readOnly), ib (b, juce::Image::BitmapData::readOnly); juce::Image::BitmapData o (out, juce::Image::BitmapData::writeOnly);
        std::vector<juce::uint8> row ((size_t) W, (juce::uint8) eStick);
        for (int y = 0; y < H; ++y)
        {
            if (! stick) regions (row, ox, y + oy);
            const auto* pw = iw.getLinePointer (y); const auto* pb = ib.getLinePointer (y); auto* po = o.getLinePointer (y); 
            {
                for (int x = 0; x < W; ++x)
                {
                    const float* q = t[row[(size_t) x]]; const auto* a = pw + x * iw.pixelStride; const auto* c = pb + x * ib.pixelStride; auto* d = po + x * o.pixelStride;
                    const juce::uint8 ar[3] = { ((const juce::PixelRGB*) a)->getRed(), ((const juce::PixelRGB*) a)->getGreen(), ((const juce::PixelRGB*) a)->getBlue() }, br[3] = { ((const juce::PixelRGB*) c)->getRed(), ((const juce::PixelRGB*) c)->getGreen(), ((const juce::PixelRGB*) c)->getBlue() };
                    juce::uint8 r[3]; for (int k = 0; k < 3; ++k) { const float v = g[br[k]] + q[k] * juce::jmax (0.0f, lin[ar[k]] - lin[br[k]]); r[k] = srgb[juce::jmin (4095, (int) (v * (4095.0f / 1.6f)))]; }
                    ((juce::PixelRGB*) d)->setARGB (255, r[0], r[1], r[2]);
                }
            }
        }
        return out;
    }
    float lin[256]; juce::uint8 srgb[4096]; juce::Image upW, upB, dnW, dnB, stW, stB, wh;
};
