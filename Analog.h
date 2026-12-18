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
    float run (float in, float f, float r, int mode = 0)
    {
        const float ih = 0.5f * (in + zi); zi = in;
        const float t0 = tanhOver (ih - r * s[3]), t1 = tanhOver (s[0]), t2 = tanhOver (s[1]), t3 = tanhOver (s[2]), t4 = tanhOver (s[3]);
        const float g0 = 1.0f / (1.0f + f * t1), g1 = 1.0f / (1.0f + f * t2), g2 = 1.0f / (1.0f + f * t3), g3 = 1.0f / (1.0f + f * t4);
        const float f3 = f * t3 * g3, f2 = f * t2 * g2 * f3, f1 = f * t1 * g1 * f2, f0 = f * t0 * g0 * f1;
        const float y3 = (g3 * s[3] + f3 * g2 * s[2] + f2 * g1 * s[1] + f1 * g0 * s[0] + f0 * in) / (1.0f + r * f0);
        const float x = t0 * (in - r * y3), y0 = t1 * g0 * (s[0] + f * x), y1 = t2 * g1 * (s[1] + f * y0), y2 = t3 * g2 * (s[2] + f * y1), y4 = t4 * g3 * (s[3] + f * y2);
        s[0] += 2.0f * f * (x - y0); s[1] += 2.0f * f * (y0 - y1); s[2] += 2.0f * f * (y1 - y2); s[3] += 2.0f * f * (y2 - y4);
        for (auto& v : s) v = juce::jlimit (-12.0f, 12.0f, v);
        if (mode == 0) return y3; if (mode == 1) return y1; if (mode == 2) return 2.6f * (y0 - y2); return x - 2.0f * y0 + y1;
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
    static constexpr int maxO = 16;
    float ph[maxO] {}, dr[maxO] {}, dv[maxO] {}, tol = 0, fOld = -1, dcx[2] {}, dcy[2] {}, lp[2] {}, fbk[2] {}, rp = 0, chp = 1, chO = 1; juce::uint32 seed = 1; Ladder lad[2];
    float hold (float x) const { juce::uint32 s = (juce::uint32) (int) x * 2654435761u + seed; s ^= s >> 15; s *= 0x85ebca6bu; s ^= s >> 13; return (float) s * 4.656613e-10f - 1.0f; }      // palier aleatoire, propre a chaque note
    HalfBand hb[2];
    void start (bool soft, Rng& rng)
    {
        for (auto& x : ph) x = 0.5f + 0.5f * rng();                           // oscillateurs libres : jamais la meme attaque
        for (auto& x : dr) x = rng() * 1.6f; tol = rng(); fOld = -1; seed = (juce::uint32) ((rng() + 1.5f) * 1.0e6f); chO = chp = 1.0f; if (soft) return;
        for (int c = 0; c < 2; ++c) { lad[c].clear(); hb[c].clear(); dcx[c] = dcy[c] = lp[c] = fbk[c] = 0; }
    }
    static float wave (Wave w, float& ph, float dt, float pw)
    {
        ph += dt; if (ph >= 1.0f) ph -= 1.0f;
        if (w == wSaw) { const float x = 2.0f * ph - 1.0f - blep (ph, dt); return x - 0.13f * (x * x - 0.3333f); }
        if (w == wSqr) { float q = ph - pw; if (q < 0) q += 1.0f; return 0.8f * ((ph < pw ? 1.0f : -1.0f) + blep (ph, dt) - blep (q, dt) + (1.0f - 2.0f * pw)); }
        if (w == wSync)                                                        // dent de scie esclave relancee a chaque tour du maitre ; pw = rapport
        {
            const float s = ph * pw, sp = s - std::floor (s), dts = juce::jmin (0.45f, dt * pw), h = pw - std::floor (pw); float y = 2.0f * sp - 1.0f;
            if (ph < dt || ph > 1.0f - dt) y -= h * blep (ph, dt); else y -= blep (sp, dts);
            return y;
        }
        const float x = std::abs (2.0f * ph - 1.0f); return 2.2f * (x - 0.5f);
    }
    void render (float* L, float* R, int n, const Patch& q, float pn, float cut, float sr, float t, float fe, bool stereo, Rng& rng)
    {
        struct O { Wave w; float dt, pw, l, r; }; O o[maxO]; int cnt = 0; const float sr2 = sr * 2.0f;
        for (int i = 0; i < maxO; ++i) { dv[i] += 0.02f * (rng() - dv[i]); dr[i] += 0.10f * dv[i] - 0.0006f * dr[i]; }      // derive de quelques cents, en secondes
        for (int i = 0; i < 4 && q.vco[i].w != wOff; ++i)
        {
            const auto& v = q.vco[i]; const float lfo = fastSin (t * (0.17f + 0.05f * (float) i) + tol), pw = v.w == wSync ? 1.15f + v.pwm * (2.6f * fe + 0.35f * lfo) : juce::jlimit (0.08f, 0.92f, 0.5f + 0.36f * v.pwm * lfo);
            const int np = v.pair ? v.uni : 1; const float lv = v.lvl / std::sqrt ((float) np);
            for (int j = 0; j < np; ++j) for (int k = 0; k < (v.pair ? 2 : 1) && cnt < maxO; ++k)
            {
                const float ct = v.cents * (float) (j + 1) / (float) np, d = juce::jlimit (-3.0f, 3.0f, dr[cnt]), wide = v.pair ? 0.30f + 0.36f * (float) (np - j) / (float) np : 0.5f;      // les plus desaccordes sont les plus larges
                const float a = v.pair ? 1.2f - wide * 0.5f : 1.0f, b = v.pair ? wide : 1.0f;
                o[cnt] = { v.w, juce::jmin (0.4f, midiHz (pn + v.st + ((k ? -ct : ct) + d) * 0.01f) / sr2), k && v.w != wSync ? 1.0f - pw : pw, lv * (k ? b : a), lv * (k ? a : b) }; ++cnt;
            }
        }
        const float f1 = std::tan (3.14159265f * juce::jmin (0.4f, cut / sr2)); if (fOld < 0) fOld = f1; const float df = (f1 - fOld) / (float) (2 * n), r = q.res * 4.0f;
        const float drv = q.drive * 0.55f, inG = drv * (1.0f + 0.35f * r), outG = 1.0f / std::sqrt (juce::jmax (0.35f, drv)); float f = fOld; fOld = f1;
        const bool sat = q.sat > 0; const float sg = q.sat * 1.5f, sb = 0.28f, so = softTanh (sb), lpk = 1.0f - std::exp (-6.2831853f * 8000.0f / sr);
        const int chs = stereo ? 2 : 1; float mix[2][64] {};
        for (int k = 0; k < cnt; ++k) if (o[k].w == wSaw)                      // boucle sans branche, vectorisee par le compilateur
        {
            const float p0 = ph[k], dt = o[k].dt, inv = 1.0f / dt, gl = o[k].l, gr = o[k].r; const int m = 2 * n;
            for (int i = 0; i < m; ++i)
            {
                float p = p0 + dt * (float) (i + 1); p -= (float) (int) p; const float u = p * inv, v = (p - 1.0f) * inv, x1 = u < 1.0f ? 2.0f * u - u * u - 1.0f : 0.0f, x2 = v > -1.0f ? v * v + 2.0f * v + 1.0f : 0.0f;
                const float x = 2.0f * p - 1.0f - x1 - x2, y = x - 0.13f * (x * x - 0.3333f); mix[0][i] += y * gl; mix[1][i] += y * gr;
            }
            float e = p0 + dt * (float) m; ph[k] = e - (float) (int) e;
        }
        else for (int i = 0; i < 2 * n; ++i) { const float u = wave (o[k].w, ph[k], o[k].dt, o[k].pw); mix[0][i] += u * o[k].l; mix[1][i] += u * o[k].r; }
        if (q.hiss > 0) for (int i = 0; i < 2 * n; ++i) { mix[0][i] += rng() * q.hiss; mix[1][i] += rng() * q.hiss; }
        if (q.ring > 0) { const float d = juce::jmin (0.45f, midiHz (pn) * q.ringR / sr2); for (int i = 0; i < 2 * n; ++i) { rp += d; if (rp >= 1.0f) rp -= 1.0f; const float m = 1.0f - q.ring + 1.6f * q.ring * fastSin (rp); mix[0][i] *= m; mix[1][i] *= m; } }
        if (chs == 1) for (int i = 0; i < 2 * n; ++i) mix[0][i] = 0.5f * (mix[0][i] + mix[1][i]);
        for (int c = 0; c < chs; ++c)
        {
            float g = f; const float fs = c ? 1.018f : 1.0f;
            for (int i = 0; i < n; ++i)
            {
                float y[2];
                for (int j = 0; j < 2; ++j)
                {
                    g += df; float x = lad[c].run ((mix[c][i * 2 + j] + rng() * 0.0008f) * inG + q.grow * softTanh (fbk[c] * 1.8f), g * fs, r, q.flt); fbk[c] = x; x *= outG;      // grow : la sortie retourne dans l'entree, le grave gronde
                    y[j] = sat ? (softTanh (x * sg + sb) - so) * 0.75f : x;
                }
                float x = hb[c].run (y[0], y[1]);
                if (sat) { dcy[c] = x - dcx[c] + 0.9988f * dcy[c]; dcx[c] = x; lp[c] += lpk * (dcy[c] - lp[c]); x = lp[c]; }
                (c ? R : L)[i] = x;
            }
        }
        if (chs == 1) for (int i = 0; i < n; ++i) R[i] = L[i];
    }
};

//==============================================================================
// Accord entier : ensemble a lignes a retard, saturation en deux etages (graves a part), poids a 190 Hz, presence a 2,3 kHz.
struct Thick
{
    static constexpr int N = 8192; float d[N] {}, lf[3] {}, low[2] {}, up[2] {}, s1[2] {}, dcx[2] {}, dcy[2] {}, t1[2] {}, t2[2] {}, bz[2][2][2] {}, ap[2][6] {}, apf[2] {}, pl = 0, vl = 0, vz[3][2][2] {}, ch[2] {}, cp = 0; int w = 0; HalfBand hb[2];
    void clear() { *this = Thick(); }
    float tap (float ms) const { const float p = (float) w - ms + (float) N; const int i = (int) p; const float f = p - (float) i; return d[i & (N - 1)] * (1 - f) + d[(i + 1) & (N - 1)] * f; }
    void process (float* L, float* R, int n, const Patch& q, float sr)
    {
        const float pre = (q.eng == MS ? 5.0f : 0.55f) / juce::jmax (1e-4f, q.gain), post = 1.0f / pre, k = q.bus, b0 = 0.16f, o = softTanh (b0), norm = 1.0f / std::pow (juce::jmax (0.3f, k), 0.75f), lpl = 1.0f - std::exp (-6.2831853f * 150.0f / sr), lps = 1.0f - std::exp (-6.2831853f * 11000.0f / (2.0f * sr)), lpt = 1.0f - std::exp (-6.2831853f * juce::jmin (q.tone, sr * 0.4f) / sr);
        struct B { float b0, b1, b2, a1, a2; }; auto bell = [sr] (float f, float db, float qf) { const float A = std::pow (10.0f, db / 40.0f), wo = 6.2831853f * f / sr, al = std::sin (wo) / (2 * qf), c = -2 * std::cos (wo), a0 = 1 / (1 + al / A); return B { (1 + al * A) * a0, c * a0, (1 - al * A) * a0, c * a0, (1 - al / A) * a0 }; };
        const B bq[2] = { bell (190, q.weight, 0.65f), bell (2300, q.pres, 0.7f) }; const float ms = sr * 0.001f;
        static const float vf[4][3] = { { 730, 1090, 2440 }, { 450, 800, 2830 }, { 290, 2250, 3010 }, { 300, 640, 2240 } }, vm[4][3] = { { 1, 0.8f, 0.45f }, { 1, 0.7f, 0.2f }, { 0.9f, 0.8f, 0.6f }, { 1, 0.4f, 0.12f } };
        float vg[3] {}, va[3] {}, pa[2] {};
        if (q.vow > 0) { vl += q.vowHz * (float) n / sr; if (vl > 1) vl -= 1; const float m = 0.5f - 0.5f * fastSin (vl + 0.25f); for (int b = 0; b < 3; ++b) { const float f = vf[q.vowA][b] * std::pow (vf[q.vowB][b] / vf[q.vowA][b], m); vg[b] = std::tan (3.14159265f * f / sr); va[b] = vm[q.vowA][b] + (vm[q.vowB][b] - vm[q.vowA][b]) * m; } }
        if (q.phas > 0) { pl += q.phasHz * (float) n / sr; if (pl > 1) pl -= 1; for (int c = 0; c < 2; ++c) { const float f = 620.0f * std::exp2 (1.7f * fastSin (pl + (float) c * 0.18f)), g = std::tan (3.14159265f * f / sr); pa[c] = (1.0f - g) / (1.0f + g); } }
        for (int i = 0; i < n; ++i)
        {
            float v[2] = { L[i] * pre, R[i] * pre };
            if (q.ens > 0)
            {
                w = (w + 1) & (N - 1); d[w] = 0.5f * (v[0] + v[1]); lf[0] += 0.53f / sr; if (lf[0] > 1) lf[0] -= 1; lf[1] += 0.83f / sr; if (lf[1] > 1) lf[1] -= 1; lf[2] += 5.6f / sr; if (lf[2] > 1) lf[2] -= 1;
                const float a = fastSin (lf[0]) * 1.5f, c = fastSin (lf[1]) * 0.9f, e = fastSin (lf[2]) * 0.10f, g = q.ens * 0.8f; v[0] += g * (tap ((4.6f + a + e) * ms) + 0.6f * tap ((7.9f - c) * ms)); v[1] += g * (tap ((4.9f - a - e) * ms) + 0.6f * tap ((8.6f + c) * ms)); const float m = 1.0f / (1.0f + 0.6f * q.ens); v[0] *= m; v[1] *= m;
            }
            for (int c = 0; c < 2; ++c)
            {
                float x = v[c];
                if (k > 0)
                {
                    low[c] += lpl * (x - low[c]); const float h = x - low[c], mid = 0.5f * (up[c] + h); up[c] = h; float y[2] = { mid, h };
                    for (auto& z : y) { z = softTanh (z * k * 1.5f + b0) - o; s1[c] += lps * (z - s1[c]); z = softTanh (s1[c] * (1.0f + 0.5f * k)); }
                    x = (hb[c].run (y[0], y[1]) * 0.9f + softTanh (low[c] * (1.0f + 0.5f * k)) * 0.95f) * norm;
                }
                for (int b = 0; b < 2; ++b) { if (b == 0 ? q.weight <= 0 : q.pres <= 0) continue; auto& z = bz[b][c]; const float y = bq[b].b0 * x + z[0]; z[0] = bq[b].b1 * x - bq[b].a1 * y + z[1]; z[1] = bq[b].b2 * x - bq[b].a2 * y; x = y; }
                if (q.vow > 0) { float s = 0; for (int b = 0; b < 3; ++b) { auto& z = vz[b][c]; const float g = vg[b], k2 = 0.13f, a1 = 1.0f / (1.0f + g * (g + k2)), v3 = x - z[1], v1 = a1 * z[0] + g * a1 * v3, v2 = z[1] + g * v1; z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; s += v1 * k2 * va[b]; } x = x * (1.0f - q.vow) * 0.8f + s * q.vow * 3.2f; }
                if (q.phas > 0) { float y = x + apf[c] * 0.55f * q.phas; for (auto& z : ap[c]) { const float o2 = -pa[c] * y + z; z = y + pa[c] * o2; y = o2; } apf[c] = softTanh (y); x = (x + y * q.phas) / (1.0f + 0.4f * q.phas); }
                if (q.crush > 0) { if (c == 0) { cp += 1.0f / (1.0f + q.crush * sr / 12000.0f); } if (cp >= 1.0f) ch[c] = std::round (x * 24.0f) / 24.0f; if (c == 1 && cp >= 1.0f) cp -= 1.0f; x = x * (1 - juce::jmin (1.0f, q.crush)) + ch[c] * juce::jmin (1.0f, q.crush); }
                if (q.tone < 13000) { t1[c] += lpt * (x - t1[c]); t2[c] += lpt * (t1[c] - t2[c]); x = t2[c]; }
                dcy[c] = x - dcx[c] + 0.9985f * dcy[c]; dcx[c] = x; (c ? R : L)[i] = dcy[c] * post;
            }
        }
    }
};
} // namespace hc
