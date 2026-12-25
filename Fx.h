#pragma once
#include "Synth.h"

//==============================================================================
// Hitchord : effets. Drive > Tape > Filter > Chorus > Flanger > Tremolo > Delay > Reverb
//==============================================================================
namespace hc
{
inline const char* const reverbNames[] = { "Off","Room","Hall","Plate","Spring","Ambient","Vintage","Shimmer","Cosmos" };
inline const char* const rateNames[]   = { "Off","1/4","1/8","1/16","1/16T","1/32" };
inline const char* const chorusNames[] = { "Off","Light","Warm","Wide","Lush" };
inline const char* const flangerNames[]= { "Off","Slow","Jet","Deep","Metal" };
inline const char* const driveNames[]  = { "Off","Tube","Drive","Dist","Fuzz" };
inline const char* const tapeNames[]   = { "Off","LoFi","Vinyl","Tape" };
inline const char* const lfoNames[]    = { "Off","Low","Medium","High" };
inline float rateBeats (int r) { static const float b[6] = { 1, 1, 0.5f, 0.25f, 1.0f / 6.0f, 0.125f }; return b[juce::jlimit (0, 5, r)]; }

struct FxParams
{
    int rev = 0, del = 0, cho = 0, fla = 0, drv = 0, tap = 0, tre = 0; bool filt = false;
    float revA = 0.5f, delA = 0.5f, choA = 0.5f, flaA = 0.5f, drvA = 0.5f, tapA = 0.5f, treA = 0.5f, cut = 1, res = 0.2f, bpm = 120;
};

struct Line
{
    std::vector<float> b; int w = 0, mask = 0;
    void prepare (int n) { int s = 1; while (s < n + 4) s <<= 1; b.assign ((size_t) s, 0.0f); mask = s - 1; w = 0; }
    void push (float x) { b[(size_t) w] = x; w = (w + 1) & mask; }
    float at (float d) const { const int i = (int) d; const float f = d - (float) i; const float a = b[(size_t) ((w - 1 - i) & mask)], c = b[(size_t) ((w - 2 - i) & mask)]; return a + (c - a) * f; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
};

class Fx
{
public:
    void prepare (float s)
    {
        sr = s; sh.prepare ((int) (sr * 0.1f)); for (auto& l : dl) l.prepare ((int) (sr * 2.2f)); for (auto& l : mod) l.prepare ((int) (sr * 0.06f)); for (auto& l : wow) l.prepare ((int) (sr * 0.05f));
        for (int i = 0; i < 8; ++i) fdn[i].prepare ((int) (sr * 0.16f)); for (auto& l : pre) l.prepare ((int) (sr * 0.12f)); for (auto& a : apl) for (auto& l : a) l.prepare ((int) (sr * 0.03f));
        reset();
    }
    void reset()
    {
        sh.clear(); shL = shH = 0; for (auto& l : dl) l.clear(); for (auto& l : mod) l.clear(); for (auto& l : wow) l.clear(); for (auto& l : fdn) l.clear(); for (auto& l : pre) l.clear(); for (auto& a : apl) for (auto& l : a) l.clear();
        for (auto& x : st) x = 0; for (auto& x : damp) x = 0; revMix = delMix = 0; quiet = 1 << 20; cutS = 1; resS = 0.2f; delT = 0; lastRev = 0;
    }
    bool sleeping() const { return quiet > (int) (sr * 20.0f); }
    void process (float* L, float* R, int n, const FxParams& p)
    {
        float pk = 0; for (int i = 0; i < n; ++i) pk = juce::jmax (pk, std::abs (L[i]), std::abs (R[i]));
        if (pk > 1e-5f) quiet = 0; else { quiet += n; if (sleeping()) return; }
        float* ch[2] = { L, R }; const float inv = 1.0f / sr;
        if (p.drv > 0)
        {
            static const float dg[5] = { 1, 2.2f, 5, 14, 40 }, og[5] = { 1, 0.72f, 0.5f, 0.34f, 0.26f };
            const float g = dg[p.drv] * std::exp2 ((p.drvA - 0.5f) * 3.0f), o = og[p.drv] / std::exp2 ((p.drvA - 0.5f) * 1.2f), a = 1 - std::exp (-twoPi * (p.drv >= 3 ? 5200.0f : 9000.0f) * inv);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i)
            {
                float x = ch[c][i] * g;
                x = p.drv == 1 ? (x > 0 ? std::tanh (x) : std::tanh (x * 0.75f) * 1.15f) : p.drv == 4 ? juce::jlimit (-0.9f, 0.75f, x * (1.2f + x * 0.2f)) : std::tanh (x + 0.15f) - 0.1489f;
                st[c] += a * (x - st[c]); dcb[c] += 0.0012f * (st[c] - dcb[c]); ch[c][i] = (st[c] - dcb[c]) * o;
            }
        }
        if (p.tap > 0)
        {
            static const float wd[4] = { 0, 0.0011f, 0.0007f, 0.0005f }, lpF[4] = { 0, 3400, 9500, 11000 }, nz[4] = { 0, 0.0012f, 0.0008f, 0.0005f };
            const float a = 1 - std::exp (-twoPi * lpF[p.tap] * (1.5f - p.tapA) * inv), wa = wd[p.tap] * (0.3f + 1.4f * p.tapA) * sr, h = 1 - std::exp (-twoPi * (p.tap == 1 ? 180.0f : 30.0f) * inv);
            const float gate = juce::jlimit (0.0f, 1.0f, 1.0f - (float) quiet * inv * 0.5f);
            for (int i = 0; i < n; ++i)
            {
                wph += (p.tap == 2 ? 0.55f : 0.9f) * inv; if (wph > 1) wph -= 1; fph += 6.3f * inv; if (fph > 1) fph -= 1;
                const float d = 6.0f + wa * (1.2f + fastSin (wph) + 0.16f * fastSin (fph));
                if (p.tap == 2 && rng() > 0.99996f) crk = 0.07f * rng(); crk *= 0.86f;
                for (int c = 0; c < 2; ++c)
                {
                    wow[c].push (ch[c][i]); float x = wow[c].at (d);
                    x = std::tanh (x * (p.tap == 3 ? 1.5f : 1.15f)) / (p.tap == 3 ? 1.3f : 1.1f);
                    st[2 + c] += a * (x - st[2 + c]); st[4 + c] += h * (st[2 + c] - st[4 + c]);
                    ch[c][i] = st[2 + c] - st[4 + c] + (rng() * nz[p.tap] + (p.tap == 2 ? crk : 0)) * p.tapA * 2 * gate;
                }
            }
        }
        {   // filtre passe-bas resonant, coupure lissee (pedale d'expression sans saccades)
            const float tg = p.filt ? p.cut : 1.0f;
            for (int i = 0; i < n; i += 16)
            {
                const int m = juce::jmin (16, n - i); cutS += (tg - cutS) * 0.035f * 48000.0f * inv; resS += (p.res - resS) * 0.03f;
                if (tg > 0.999f && cutS > 0.998f) { for (int c = 0; c < 2; ++c) sv[c][0] = sv[c][1] = 0; continue; }
                const float f = juce::jmin (sr * 0.45f, 20.0f * std::pow (1000.0f, cutS)), g = std::tan (3.14159f * f * inv), k = 2 - 1.85f * resS, a1 = 1 / (1 + g * (g + k));
                for (int c = 0; c < 2; ++c) for (int j = i; j < i + m; ++j)
                { const float v3 = ch[c][j] - sv[c][1], v1 = a1 * sv[c][0] + g * a1 * v3, v2 = sv[c][1] + g * v1; sv[c][0] = 2 * v1 - sv[c][0]; sv[c][1] = 2 * v2 - sv[c][1]; ch[c][j] = v2; }
            }
        }
        if (p.cho > 0)
        {
            static const float rt[5] = { 0, 0.6f, 0.45f, 0.8f, 0.35f }, dp[5] = { 0, 0.0012f, 0.0022f, 0.0028f, 0.0036f }, mx[5] = { 0, 0.35f, 0.45f, 0.6f, 0.65f }; const int tp = p.cho == 4 ? 3 : 2;
            const float m = mx[p.cho] * (0.4f + 1.2f * p.choA), d = dp[p.cho] * sr;
            for (int i = 0; i < n; ++i)
            {
                cph += rt[p.cho] * inv; if (cph > 1) cph -= 1; const float in[2] = { L[i], R[i] };
                for (int c = 0; c < 2; ++c)
                { mod[c].push (in[c]); float w = 0; for (int t = 0; t < tp; ++t) w += mod[c].at (0.009f * sr + d * (1.1f + fastSin (cph + (float) t / (float) tp + (c ? 0.25f : 0)))); ch[c][i] = in[c] * (1 - 0.35f * m) + w * m / std::sqrt ((float) tp); }
            }
        }
        if (p.fla > 0)
        {
            static const float rt[5] = { 0, 0.12f, 0.3f, 0.18f, 0.5f }, fb[5] = { 0, 0.35f, 0.72f, 0.6f, -0.82f }, dp[5] = { 0, 0.002f, 0.0035f, 0.005f, 0.0012f }; const float m = juce::jmin (0.9f, 1.1f * p.flaA);
            for (int i = 0; i < n; ++i)
            {
                lph += rt[p.fla] * inv; if (lph > 1) lph -= 1;
                for (int c = 0; c < 2; ++c) { const float x = ch[c][i]; const float w = mod[2 + c].at (0.0004f * sr + dp[p.fla] * sr * (0.5f + 0.5f * fastSin (lph + (c ? 0.2f : 0)))); mod[2 + c].push (x + std::tanh (w * fb[p.fla])); ch[c][i] = (x + w * m) * (1 - 0.3f * m); }
            }
        }
        if (p.tre > 0)
        {
            const float f = p.bpm / 60.0f / rateBeats (p.tre);
            for (int i = 0; i < n; ++i) { tph += f * inv; if (tph > 1) tph -= 1; const float g = 1 - p.treA * (0.5f - 0.5f * fastSin (tph + 0.25f)); trS += (g - trS) * 0.01f; L[i] *= trS; R[i] *= trS; }
        }
        {   // delay croise, sature et assombri a chaque repetition
            const float tg = p.del > 0 ? 0.15f + 0.6f * p.delA : 0; const float t = juce::jmin (2.1f, rateBeats (juce::jmax (1, p.del)) * 60.0f / p.bpm * (p.del == 2 ? 1.5f : 1.0f)) * sr;
            if (delT <= 0) delT = t; const float fb = 0.28f + 0.42f * p.delA;
            if (tg > 0 || delMix > 0.0005f) for (int i = 0; i < n; ++i)
            {
                delMix += (tg - delMix) * 0.0008f; delT += (t - delT) * 0.0004f;
                const float a = dl[0].at (delT), b = dl[1].at (delT);
                st[6] += 0.32f * (a - st[6]); st[7] += 0.32f * (b - st[7]);
                dl[0].push (std::tanh ((L[i] + R[i]) * 0.5f + st[7] * fb)); dl[1].push (st[6] * (p.delA > 0 ? 0.98f : 0.98f));
                L[i] += a * delMix; R[i] += b * delMix;
            }
        }
        reverb (L, R, n, p);
    }
private:
    void reverb (float* L, float* R, int n, const FxParams& p)
    {
        struct T { float size, rt, dampF, pre, mod, mix; };
        static const T t[9] = { { 1, 1, 6000, 0, 0, 0 }, { 0.45f, 0.65f, 7000, 0.004f, 0.2f, 0.5f }, { 1.0f, 2.6f, 5200, 0.022f, 0.6f, 0.55f }, { 0.62f, 1.9f, 9500, 0.002f, 0.4f, 0.5f },
                                { 0.36f, 1.6f, 3400, 0.0f, 0.1f, 0.6f }, { 1.35f, 6.5f, 4200, 0.035f, 1.2f, 0.7f }, { 0.75f, 1.8f, 3000, 0.012f, 1.5f, 0.6f },
                                { 1.45f, 7.5f, 6500, 0.04f, 1.4f, 0.62f }, { 1.9f, 16.0f, 3800, 0.06f, 2.0f, 0.8f } };
        if (p.rev > 0) lastRev = p.rev;
        const float tg = p.rev > 0 ? t[p.rev].mix * p.revA * 1.5f : 0.0f; if (tg <= 0 && revMix < 0.0004f) return;
        const T& q = t[juce::jmax (1, lastRev)];
        static const float len[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0683f, 0.0797f };
        float d[8], g[8]; for (int i = 0; i < 8; ++i) { d[i] = len[i] * q.size * sr; g[i] = std::pow (10.0f, -3.0f * len[i] * q.size / q.rt); }
        const float a = 1 - std::exp (-twoPi * q.dampF / sr); static const float apT[4] = { 0.0047f, 0.0071f, 0.0113f, 0.0163f };
        for (int i = 0; i < n; ++i)
        {
            revMix += (tg - revMix) * 0.0006f; rph += 0.37f / sr; if (rph > 1) rph -= 1;
            float in[2] = { L[i], R[i] };
            if (lastRev == 7)                                              // Shimmer : la queue remonte d'une octave (deux grains fondus) et repart dans la reverb
            {
                shP += 1.0f / (0.085f * sr); if (shP >= 1) shP -= 1; const float w = 0.085f * sr, p2 = shP + 0.5f >= 1 ? shP - 0.5f : shP + 0.5f, g1 = 0.5f - 0.5f * fastSin (shP + 0.25f), g2 = 1.0f - g1;
                const float up = sh.at (2 + w * (1 - shP)) * g1 + sh.at (2 + w * (1 - p2)) * g2; shL += 0.5f * (up - shL); shH += 0.02f * (shL - shH); const float u = (shL - shH) * 0.32f; in[0] += u; in[1] += u;
            }
            for (int c = 0; c < 2; ++c)
            {
                pre[c].push (in[c]); float x = pre[c].at (q.pre * sr + 1);
                for (int k = 0; k < 4; ++k) { auto& l = apl[c][k]; const float z = l.at (apT[k] * (c ? 1.07f : 1) * sr * juce::jmin (1.0f, 0.5f + q.size * 0.5f)); const float y = z - 0.62f * x; l.push (x + 0.62f * y); x = y; }
                in[c] = x;
            }
            float o[8], s = 0;
            for (int k = 0; k < 8; ++k) { const float y = fdn[k].at (d[k] + q.mod * 6.0f * (1 + fastSin (rph + (float) k * 0.125f))); damp[k] += a * (y - damp[k]); o[k] = damp[k] * g[k]; }
            for (int h = 1; h < 8; h <<= 1) for (int k = 0; k < 8; k += h * 2) for (int m = k; m < k + h; ++m) { const float u = o[m], v = o[m + h]; o[m] = (u + v) * 0.70710678f; o[m + h] = (u - v) * 0.70710678f; }
            for (int k = 0; k < 8; ++k) fdn[k].push (o[k] + in[k & 1] * 0.5f); (void) s;
            const float wl = o[0] + o[2] + o[4] - o[6], wr = o[1] + o[3] - o[5] + o[7];
            if (lastRev == 7) sh.push (0.35f * (wl + wr));
            L[i] += wl * revMix * 0.75f; R[i] += wr * revMix * 0.75f;
        }
    }
    float sr = 48000, st[8] {}, dcb[2] {}, sv[2][2] {}, damp[8] {}, cutS = 1, resS = 0.2f, wph = 0, fph = 0, cph = 0, lph = 0, tph = 0, trS = 1, rph = 0, delMix = 0, delT = 0, revMix = 0, crk = 0;
    int quiet = 1 << 20, lastRev = 0; Rng rng; float shP = 0, shL = 0, shH = 0; Line sh, dl[2], mod[4], wow[2], fdn[8], pre[2], apl[2][4];
};

//==============================================================================
// Vocoder : la voix de l'entree du plugin sculpte l'accord tenu. 16 bandes de 100 Hz a 8 kHz, niveau d'entree
// regle tout seul (jusqu'a +40 dB) (une voix douce ou forte donne le meme resultat), souffle pour les consonnes, formant decale.
//==============================================================================
struct Vocoder
{
    static constexpr int nb = 16;
    struct Bp { float b0 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        void set (float f, float q, float sr) { const float w = 6.2831853f * juce::jmin (f, sr * 0.45f) / sr, al = std::sin (w) / (2 * q), a0 = 1 + al; b0 = al / a0; b2 = -al / a0; a1 = -2 * std::cos (w) / a0; a2 = (1 - al) / a0; }
        float run (float x) { const float y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
        void clear() { x1 = x2 = y1 = y2 = 0; } };
    Bp mod[nb], car[2][nb]; float env[nb] {}, fc[nb] {}, sr = 48000, form = -1, agc = 0, gate = 0, aA = 0, aR = 0, slow = 0, lim = 0, aL = 0; uint32_t seed = 0x1234567u; bool live = false;
    void prepare (float s)
    {
        sr = s; form = -1; for (int i = 0; i < nb; ++i) { fc[i] = 100.0f * std::pow (80.0f, (float) i / (float) (nb - 1)); mod[i].set (fc[i], 5.5f, sr); env[i] = 0; mod[i].clear(); }
        aA = 1 - std::exp (-1.0f / (0.0015f * sr)); aR = 1 - std::exp (-1.0f / (0.030f * sr)); slow = 1 - std::exp (-1.0f / (0.35f * sr)); agc = 0.0016f; gate = 0; live = false; lim = 0; aL = 1 - std::exp (-1.0f / (0.08f * sr));
    }
    void idle() { if (! live) return; live = false; for (int i = 0; i < nb; ++i) { env[i] = 0; mod[i].clear(); car[0][i].clear(); car[1][i].clear(); } agc = 0.0016f; gate = 0; lim = 0; }
    void process (float* l, float* r, const float* in, int m, float formant, float breath, float dry)
    {
        if (std::abs (formant - form) > 0.002f) { form = formant; const float sh = std::pow (2.0f, (formant - 0.5f) * 2.0f); for (int i = 0; i < nb; ++i) for (auto& c : car) c[i].set (fc[i] * sh, 5.5f, sr); }
        live = true;
        for (int j = 0; j < m; ++j)
        {
            float x = in != nullptr ? in[j] : 0.0f;
            agc += (x * x - agc) * slow; const float rms = std::sqrt (agc + 1e-12f);            // entree ramenee vers -18 dBFS, jusqu'a +40 dB
            const float tg = rms > 0.0006f ? 1.0f : 0.0f; gate += (tg - gate) * (tg > gate ? 0.01f : 0.0004f);
            x *= juce::jmin (100.0f, 0.126f / juce::jmax (rms, 1e-4f)) * gate;
            seed = seed * 1664525u + 1013904223u; const float nz = ((float) (seed >> 9) * (1.0f / 4194304.0f) - 1.0f) * breath * 0.18f;
            const float cl = l[j], cr = r[j]; float ol = 0, orr = 0;
            for (int i = 0; i < nb; ++i)
            {
                const float v = std::abs (mod[i].run (x)); env[i] += (v - env[i]) * (v > env[i] ? aA : aR);
                const float n = i >= 10 ? nz : 0.0f, g = env[i] * (1.0f + 0.06f * (float) i);       // un peu plus de presence vers l'aigu
                ol += car[0][i].run (cl + n) * g; orr += car[1][i].run (cr + n) * g;
            }
            ol *= 22.0f; orr *= 22.0f; const float p = juce::jmax (std::abs (ol), std::abs (orr)); lim = p > lim ? p : lim + (p - lim) * aL; const float lg = lim > 0.4f ? 0.4f / lim : 1.0f;       // consonnes : pas de crete
            l[j] = ol * lg + cl * dry; r[j] = orr * lg + cr * dry;
        }
    }
};
} // namespace hc
