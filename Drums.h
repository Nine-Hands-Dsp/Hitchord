#pragma once
#include "Synth.h"

//==============================================================================
// Hitchord : batterie. Sons entierement synthetises, calcules une fois a la frequence du projet, puis lus.
//==============================================================================
namespace hc
{
enum DrumSnd { dKick, dClap, dSnare, dHat, dTom, dRide, dOpen, numDrums };
inline const char* const drumNames[numDrums] = { "KICK","CLAP","SNARE","HAT","TOM","RIDE","OPEN" };
constexpr int numKits = 8;
inline const char* const kitNames[numKits] = { "Tight","x0x Box","x9x Box","Linear","Rhythm 78","Trap","Boom Bap","Lo-Fi" };
inline const int drumGM[numDrums] = { 36, 39, 38, 42, 45, 51, 46 };

struct KitDef { float kf, kd, kp, kc, sf, sd, sn, hf, hd, od, tf, cr, dr; };   // kick freq/duree/pitch/clic, snare freq/duree/bruit, hat freq/duree, open duree, tom freq, crush, drive
inline const KitDef& kitDef (int k)
{
    static const KitDef d[numKits] = {
        { 52, 0.22f, 5.0f, 0.5f, 190, 0.16f, 0.75f, 7800, 0.045f, 0.30f, 120, 0,    1.2f },
        { 46, 0.75f, 3.2f, 0.15f,175, 0.20f, 0.60f, 8200, 0.050f, 0.45f, 95,  0,    1.0f },
        { 54, 0.32f, 6.0f, 0.8f, 200, 0.22f, 0.85f, 9000, 0.055f, 0.38f, 110, 0,    1.6f },
        { 60, 0.20f, 4.0f, 0.9f, 220, 0.18f, 0.70f, 7000, 0.060f, 0.32f, 130, 0.15f,1.3f },
        { 66, 0.16f, 2.2f, 0.2f, 260, 0.10f, 0.55f, 9500, 0.035f, 0.22f, 170, 0,    0.9f },
        { 40, 1.10f, 5.0f, 0.5f, 210, 0.16f, 0.90f, 10500,0.030f, 0.35f, 85,  0,    2.4f },
        { 56, 0.26f, 4.5f, 0.9f, 185, 0.24f, 0.80f, 6200, 0.055f, 0.28f, 105, 0.45f,2.6f },
        { 50, 0.24f, 3.5f, 0.3f, 170, 0.20f, 0.60f, 4800, 0.060f, 0.30f, 100, 0.65f,1.8f } };
    return d[juce::jlimit (0, numKits - 1, k)];
}

class Drums
{
public:
    void prepare (float s)
    {
        sr = s; Rng rng;
        for (int k = 0; k < numKits; ++k) for (int i = 0; i < numDrums; ++i) make (bank[k][i], kitDef (k), i, k, rng);
        for (auto& v : voices) v = {};
        click.assign ((size_t) (sr * 0.03f), 0.0f);
        for (size_t i = 0; i < click.size(); ++i) click[i] = 0.5f * std::sin (twoPi * 1600.0f * (float) i / sr) * std::exp (-(float) i / (sr * 0.006f));
    }
    void hit (int kit, int d, float vel)
    {
        if (d < 0 || d >= numDrums) return;
        if (d == dHat || d == dOpen) for (auto& v : voices) if (v.b != nullptr && (v.d == dOpen || v.d == dHat)) v.fade = 1.0f;       // le charley ferme coupe l'ouvert
        start (&bank[juce::jlimit (0, numKits - 1, kit)][d], d, vel * vel);
    }
    void tick (bool accent) { start (&click, -1, accent ? 0.9f : 0.5f); }
    void render (float* L, float* R, int n)
    {
        static const float pan[numDrums] = { 0, 0.08f, 0, 0.25f, -0.3f, -0.25f, 0.25f };
        for (auto& v : voices)
        {
            if (v.b == nullptr) continue;
            const float p = v.d >= 0 ? pan[v.d] : 0; const float gl = v.g * (1 - juce::jmax (0.0f, p)), gr = v.g * (1 + juce::jmin (0.0f, p));
            for (int i = 0; i < n; ++i)
            {
                if (v.pos >= (int) v.b->size()) { v.b = nullptr; break; }
                const float x = (*v.b)[(size_t) v.pos++] * v.fade; L[i] += x * gl; R[i] += x * gr;
                if (v.fade < 1.0f || v.cut) { v.cut = true; v.fade *= 0.997f; if (v.fade < 0.001f) { v.b = nullptr; break; } }
            }
        }
    }
    const std::vector<float>& sound (int k, int d) const { return bank[k][d]; }
private:
    struct V { const std::vector<float>* b = nullptr; int pos = 0, d = 0; float g = 1, fade = 1; bool cut = false; };
    void start (const std::vector<float>* b, int d, float g)
    {
        if (d == dHat || d == dOpen) for (auto& v : voices) if (v.b != nullptr && (v.d == dOpen || v.d == dHat)) v.cut = true;
        auto& v = voices[next]; next = (next + 1) % voices.size(); v = { b, 0, d, g, 1.0f, false };
    }
    void make (std::vector<float>& o, const KitDef& k, int d, int kit, Rng& rng)
    {
        const float len = d == dKick ? k.kd * 2.2f : d == dSnare ? k.sd * 3 : d == dHat ? k.hd * 6 : d == dOpen ? k.od * 4 : d == dRide ? 1.4f : d == dTom ? 0.6f : 0.4f;
        const int n = (int) (sr * len); o.assign ((size_t) n, 0.0f);
        float ph = 0, ph2 = 0, lp = 0, hp = 0, hx = 0, lp2 = 0, mp[6] {}; float hold = 0; int hc_ = 0;
        auto highpass = [&] (float x, float f) { const float a = std::exp (-twoPi * f / sr); hp = a * (hp + x - hx); hx = x; return hp; };
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / sr; float x = 0;
            if (d == dKick)
            {
                const float f = k.kf * (1.0f + k.kp * std::exp (-t / 0.018f) + 0.35f * std::exp (-t / 0.09f)); ph += f / sr;
                x = std::sin (twoPi * ph) * std::exp (-t / (k.kd * 0.42f)) + k.kc * 0.5f * rng() * std::exp (-t / 0.0025f);
                x = std::tanh (x * k.dr) / std::tanh (k.dr) * 0.95f;
            }
            else if (d == dSnare)
            {
                ph += k.sf * (1 + 0.4f * std::exp (-t / 0.01f)) / sr; ph2 += k.sf * 1.72f / sr;
                const float nz = highpass (rng(), 1400);
                lp += 0.6f * (nz - lp);
                x = (std::sin (twoPi * ph) + 0.5f * std::sin (twoPi * ph2)) * 0.55f * std::exp (-t / (k.sd * 0.35f)) + lp * k.sn * 0.8f * std::exp (-t / (k.sd * 0.6f));
                x = std::tanh (x * k.dr) * 0.8f;
            }
            else if (d == dClap)
            {
                const float nz = rng(); lp += (twoPi * 1900 / sr) * (nz - lp); lp2 += (twoPi * 700 / sr) * (nz - lp2);
                float e = std::exp (-juce::jmax (0.0f, t - 0.03f) / 0.07f);
                for (int j = 0; j < 3; ++j) if (t >= 0.01f * (float) j && t < 0.01f * (float) (j + 1)) e = std::exp (-(t - 0.01f * (float) j) / 0.0045f);
                x = (lp - lp2) * e * 2.6f; x = std::tanh (x * k.dr) * 0.75f;
            }
            else if (d == dHat || d == dOpen || d == dRide)
            {
                static const float r[6] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };
                const float b = d == dRide ? 410.0f : 320.0f; float m = 0;
                for (int j = 0; j < 6; ++j) { mp[j] += b * r[j] / sr; mp[j] -= std::floor (mp[j]); m += mp[j] < 0.5f ? 1.0f : -1.0f; }
                m = m / 6.0f + (d == dRide ? 0.12f : 0.45f) * rng();
                const float y = highpass (m, d == dRide ? 3800 : k.hf * 0.85f); lp += 0.75f * (y - lp);
                const float tau = d == dHat ? k.hd : d == dOpen ? k.od : 0.42f;
                x = lp * std::exp (-t / tau) * (d == dRide ? 0.55f : 1.0f);
                if (d == dRide) { ph += 2650 / sr; x += 0.10f * std::sin (twoPi * ph) * std::exp (-t / 0.35f); }
            }
            else { ph += k.tf * (1 + 0.8f * std::exp (-t / 0.04f)) / sr; x = std::sin (twoPi * ph) * std::exp (-t / 0.16f) + 0.12f * rng() * std::exp (-t / 0.01f); x = std::tanh (x * k.dr) * 0.8f; }
            if (k.cr > 0)                                                   // echantillonneur 12 bits / basse frequence
            {
                const int step = juce::jmax (1, (int) (sr / (30000.0f - 22000.0f * k.cr)));
                if (hc_++ % step == 0) hold = std::round (x * (512.0f - 420.0f * k.cr)) / (512.0f - 420.0f * k.cr);
                x = hold;
            }
            const float fadeOut = juce::jmin (1.0f, (float) (n - i) / (sr * 0.01f));
            o[(size_t) i] = x * fadeOut * 0.62f;
        }
        (void) kit;
    }
    float sr = 48000; std::vector<float> bank[numKits][numDrums], click; std::array<V, 24> voices; size_t next = 0;
};

//==============================================================================  rythmes : 10 styles x 8 variations, 16 pas (x fort, o faible)
constexpr int numStyles = 10, numVars = 8;
inline const char* const styleNames[numStyles] = { "Rock","Break","Dub","Funk","House","Dembow","Swing","Boom Bap","Trip-Hop","Trap" };
inline const char* const varNames[numVars] = { "Original","Ghost","16th","Push","Fill","Half","Double","Percs" };
struct Beat { const char *k, *s, *h, *o, *x; int xd; float swing; };
inline const Beat& beat (int s)
{
    static const Beat b[numStyles] = {
        { "x.....x.x.......","....x.......x...","x.x.x.x.x.x.x.x.","................","................", dRide, 0 },
        { "x.x.......xx....","....x..o.o..x..o","x.x.x.x.x.x.x.x.","..............x.","................", dRide, 0 },
        { "........x.......","........x.......","..x...x...x...x.","......x.........","....o.......o...", dRide, 0.10f },
        { "x..x..x...x..x..","....x..o.o..x..o","x.xxx.xxx.xxx.xx","......x.........","................", dRide, 0.06f },
        { "x...x...x...x...","................","o.o.o.o.o.o.o.o.","..x...x...x...x.","....x.......x...", dClap, 0 },
        { "x...x...x...x...","...x..x....x..x.","x.x.x.x.x.x.x.x.","................","................", dRide, 0 },
        { "x.......x.......","....x.......x...","................","................","x...x.x.x...x.x.", dRide, 0.33f },
        { "x......x..x.....","....x.......x...","x.x.x.x.x.x.x.x.","..............x.","................", dRide, 0.22f },
        { "x.....x...x.....","....x.......x..o","x.o.x.o.x.o.x.o.","......x.........","..........o.....", dTom,  0.18f },
        { "x......x..x.....","........x.......","x.x.x.xxx.x.xxxx","................","........x.......", dClap, 0 } };
    return b[s];
}
// force (0 = rien) du son d au pas i (0..63 = 4 mesures)
inline float beatHit (int style, int var, int d, int i)
{
    const auto& b = beat (style); int st = i % 16; const int bar = (i / 16) % 4;
    if (var == 5) { if (i % 2) return 0; st = (i / 2) % 16; }              // moitie de vitesse
    if (var == 6) st = (i * 2) % 16;
    auto at = [] (const char* p, int k) { const char c = p[k & 15]; return c == 'x' ? 0.95f : c == 'o' ? 0.45f : 0.0f; };
    float v = 0;
    if (d == dKick)  v = at (b.k, st);
    if (d == dSnare) v = at (b.s, st);
    if (d == dHat)   v = at (b.h, st) * (st % 4 == 0 ? 0.85f : 0.65f);
    if (d == dOpen)  v = at (b.o, st) * 0.7f;
    if (d == b.xd && b.x[st] != '.') v = juce::jmax (v, at (b.x, st) * 0.85f);
    if (var == 1 && d == dSnare && v == 0 && (st == 7 || st == 9 || st == 15)) v = 0.28f;
    if (var == 2 && d == dHat) v = juce::jmax (v, st % 2 ? 0.38f : 0.6f);
    if (var == 3 && d == dKick && (st == 15 || (bar % 2 && st == 11))) v = 0.8f;
    if (var == 4 && bar == 3 && st >= 12) { if (d == dSnare) v = 0.55f + 0.1f * (float) (st - 12); if (d == dTom && st >= 14) v = 0.85f; if (d == dHat) v = 0; }
    if (var == 7) { if (d == dTom && (st == 3 || st == 11 || st == 14)) v = 0.5f; if (d == dRide && st % 4 == 2) v = 0.4f; }
    return v;
}
} // namespace hc
