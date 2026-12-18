#pragma once
//==============================================================================
// Hitchord : voix analogique epaisse.
//  - jusqu'a huit oscillateurs a derive lente independante, dents de scie legerement courbees ;
//  - melangeur puis filtre en echelle 24 dB non lineaire, sans retard dans la boucle de resonance, un par canal ;
//  - saturation asymetrique facultative ; tout tourne en frequence double, puis filtre demi-bande.
// Inclus par Synth.h (Patch, Wave, Rng, blep, fastSin, midiHz).
//==============================================================================
namespace hc
{
inline float tanhOver (float x) { const float a = x * x; return ((a + 105.0f) * a + 945.0f) / ((15.0f * a + 420.0f) * a + 945.0f); }       // tanh (x) / x
inline float softTanh (float x) { x = juce::jlimit (-4.6f, 4.6f, x); return x * tanhOver (x); }

struct Ladder
{
    float s[4] {}, zi = 0;
    void clear() { for (auto& x : s) x = 0; zi = 0; }
    // f = tan (pi fc / fs), r = resonance (4 = auto-oscillation) ; chaque etage est linearise autour de son etat
    float run (float in, float f, float r)
    {
        const float ih = 0.5f * (in + zi); zi = in;
        const float t0 = tanhOver (ih - r * s[3]), t1 = tanhOver (s[0]), t2 = tanhOver (s[1]), t3 = tanhOver (s[2]), t4 = tanhOver (s[3]);
        const float g0 = 1.0f / (1.0f + f * t1), g1 = 1.0f / (1.0f + f * t2), g2 = 1.0f / (1.0f + f * t3), g3 = 1.0f / (1.0f + f * t4);
        const float f3 = f * t3 * g3, f2 = f * t2 * g2 * f3, f1 = f * t1 * g1 * f2, f0 = f * t0 * g0 * f1;
        const float y3 = (g3 * s[3] + f3 * g2 * s[2] + f2 * g1 * s[1] + f1 * g0 * s[0] + f0 * in) / (1.0f + r * f0);
        const float x = t0 * (in - r * y3), y0 = t1 * g0 * (s[0] + f * x), y1 = t2 * g1 * (s[1] + f * y0), y2 = t3 * g2 * (s[2] + f * y1), y4 = t4 * g3 * (s[3] + f * y2);
        s[0] += 2.0f * f * (x - y0); s[1] += 2.0f * f * (y0 - y1); s[2] += 2.0f * f * (y1 - y2); s[3] += 2.0f * f * (y2 - y4);
        for (auto& v : s) v = juce::jlimit (-12.0f, 12.0f, v);
        return y3;
    }
};

struct HalfBand                                                               // decimation par deux, 47 coefficients, rejection > 80 dB
{
    static constexpr int M = 12; float h[M], z[128] {}; int p = 0;
    HalfBand() { float sum = 0; for (int k = 0; k < M; ++k) { const float n = (float) (2 * k + 1), w = 0.42f + 0.5f * std::cos (3.14159265f * n / 24.0f) + 0.08f * std::cos (2.0f * 3.14159265f * n / 24.0f); h[k] = std::sin (0.5f * 3.14159265f * n) / (3.14159265f * n) * w; sum += h[k]; } for (auto& x : h) x *= 0.25f / sum; }
    void clear() { for (auto& x : z) x = 0; }
    float run (float a, float b) { p = (p + 2) & 63; put (p, a); put (p + 1, b); const float* c = z + 64 + p + 1 - 2 * M; float y = 0.5f * c[0]; for (int k = 0; k < M; ++k) y += h[k] * (c[-(2 * k + 1)] + c[2 * k + 1]); return y; }
    void put (int i, float v) { z[i] = v; z[i + 64] = v; }
};

struct AnalogVoice
{
    float ph[8] {}, dr[8] {}, dv[8] {}, tol = 0, fOld = -1, dcx[2] {}, dcy[2] {}, lp[2] {}; Ladder lad[2]; HalfBand hb[2];
    void start (bool soft, Rng& rng)
    {
        for (auto& x : ph) x = 0.5f + 0.5f * rng();                           // oscillateurs libres : jamais la meme attaque
        for (auto& x : dr) x = rng() * 1.6f; tol = rng(); fOld = -1; if (soft) return;
        for (int c = 0; c < 2; ++c) { lad[c].clear(); hb[c].clear(); dcx[c] = dcy[c] = lp[c] = 0; }
    }
    static float wave (Wave w, float& ph, float dt, float pw)
    {
        ph += dt; if (ph >= 1.0f) ph -= 1.0f;
        if (w == wSaw) { const float x = 2.0f * ph - 1.0f - blep (ph, dt); return x - 0.13f * (x * x - 0.3333f); }
        if (w == wSqr) { float q = ph - pw; if (q < 0) q += 1.0f; return 0.8f * ((ph < pw ? 1.0f : -1.0f) + blep (ph, dt) - blep (q, dt) + (1.0f - 2.0f * pw)); }
        const float x = std::abs (2.0f * ph - 1.0f); return 2.2f * (x - 0.5f);
    }
    void render (float* L, float* R, int n, const Patch& q, float pn, float cut, float sr, float t, bool stereo, Rng& rng)
    {
        const float sr2 = sr * 2.0f; float dt[8] {}, pw[4], lv[4]; int cnt = 0;
        for (int i = 0; i < 8; ++i) { dv[i] += 0.02f * (rng() - dv[i]); dr[i] += 0.10f * dv[i] - 0.0006f * dr[i]; }      // derive de quelques cents, en secondes
        for (int i = 0; i < 4; ++i)
        {
            const auto& o = q.vco[i]; lv[i] = o.lvl; pw[i] = 0.5f + 0.36f * o.pwm * fastSin (t * (0.17f + 0.05f * (float) i) + tol); if (o.w == wOff) break; cnt = i + 1;
            for (int k = 0; k < 2; ++k) dt[i * 2 + k] = juce::jmin (0.4f, midiHz (pn + o.st + ((k ? -o.cents : o.cents) + juce::jlimit (-3.0f, 3.0f, dr[i * 2 + k])) * 0.01f) / sr2);
        }
        const float f1 = std::tan (3.14159265f * juce::jmin (0.4f, cut / sr2)); if (fOld < 0) fOld = f1; const float df = (f1 - fOld) / (float) (2 * n), r = q.res * 4.0f;
        const float drv = q.drive * 0.55f, inG = drv * (1.0f + 0.35f * r), outG = 1.0f / std::sqrt (juce::jmax (0.35f, drv)); float f = fOld; fOld = f1;
        const bool sat = q.sat > 0; const float sg = q.sat * 1.5f, sb = 0.28f, so = softTanh (sb), lpk = 1.0f - std::exp (-6.2831853f * 6500.0f / sr);
        const int chs = stereo ? 2 : 1;
        for (int i = 0; i < n; ++i)
        {
            float y[2][2];
            for (int j = 0; j < 2; ++j)
            {
                float a = 0, b = 0; f += df;
                for (int k = 0; k < cnt; ++k)
                {
                    const auto& o = q.vco[k]; const float u = wave (o.w, ph[k * 2], dt[k * 2], pw[k]) * lv[k];
                    if (o.pair) { const float v = wave (o.w, ph[k * 2 + 1], dt[k * 2 + 1], 1.0f - pw[k]) * lv[k]; a += u * 0.86f + v * 0.34f; b += v * 0.86f + u * 0.34f; } else { a += u; b += u; }
                }
                if (chs == 1) a = 0.5f * (a + b);
                const float nz = rng() * 0.0008f; float w[2] = { a, b };
                for (int c = 0; c < chs; ++c)
                {
                    float x = lad[c].run ((w[c] + nz) * inG, c ? f * 1.018f : f, r) * outG;
                    if (sat) x = (softTanh (x * sg + sb) - so) * 0.75f;
                    y[c][j] = x;
                }
            }
            for (int c = 0; c < chs; ++c)
            {
                float x = hb[c].run (y[c][0], y[c][1]);
                if (sat) { dcy[c] = x - dcx[c] + 0.9988f * dcy[c]; dcx[c] = x; lp[c] += lpk * (dcy[c] - lp[c]); x = lp[c]; }
                (c ? R : L)[i] = x;
            }
            if (chs == 1) R[i] = L[i];
        }
    }
};
} // namespace hc
