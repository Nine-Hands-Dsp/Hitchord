#pragma once
#include <juce_core/juce_core.h>
#include <cmath>
#include <vector>
#include <array>
#include <memory>

//==============================================================================
// Hitchord : moteur sonore hybride (analogique, FM, additif, corde pincee, formants, bruit, sample).
// 28 sons entierement synthetises, aucun echantillon.
//==============================================================================
namespace hc
{
constexpr float twoPi = 6.28318530718f;
inline float midiHz (float n) { return 440.0f * std::exp2 ((n - 69.0f) / 12.0f); }
inline float fastSin (float x)                                             // x en tours, sinus par polynome (erreur < 0,1 %)
{
    x -= std::floor (x); x = x * 2.0f - 1.0f;                              // -1..1
    const float y = 4.0f * x * (1.0f - std::abs (x));
    return -(0.225f * (y * std::abs (y) - y) + y);
}
struct Rng { uint32_t s = 0x1234567; float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * 4.6566129e-10f; } };

enum Eng : uint8_t { VA, FM, ADD, PLUCK, VOX, NOISE, SMP };
enum Wave : uint8_t { wSaw, wSqr, wTri, wSin, wOff };

struct Patch
{
    const char* name; const char* cat; Eng eng;
    // VA : w1 + w2 (demi-tons, desaccord en cents, niveau), sub, souffle ; filtre : coupure (Hz), suivi, env, res
    Wave w1 = wSaw, w2 = wOff; float st2 = 0, det = 8, l2 = 1, pw = 0.5f, sub = 0, noise = 0;
    float cut = 18000, track = 0.4f, fenv = 0, fdec = 0.4f, res = 0.1f;
    // FM : deux paires porteuse / modulante
    float r1 = 1, i1 = 1, d1 = 1, r2 = 1, i2 = 0, d2 = 1, c2 = 1, mix2 = 0, fb = 0;
    // enveloppe (s), vibrato propre, tremolo propre, gain
    float a = 0.005f, d = 0.3f, s = 0.8f, r = 0.25f, vib = 0, vibHz = 5.2f, trem = 0, tremHz = 5, gain = 1;
    int var = 0;                                                            // variante propre au moteur
};

inline const std::vector<Patch>& patches()
{
    static const std::vector<Patch> p = []
    {
        std::vector<Patch> v;
        auto add = [&v] (const char* n, const char* c, Eng e) -> Patch& { v.push_back (Patch { n, c, e }); return v.back(); };
        { auto& q = add ("Saw","SYNTH",VA);          q.w2 = wSaw; q.det = 11; q.l2 = 0.9f; q.cut = 3800; q.fenv = 0.5f; q.fdec = 0.5f; q.a = 0.008f; q.d = 0.6f; q.s = 0.8f; q.r = 0.35f; q.gain = 0.53f; }
        { auto& q = add ("Saw Bass","BASS",VA);      q.w2 = wSqr; q.st2 = -12; q.l2 = 0.6f; q.det = 5; q.sub = 0.5f; q.cut = 520; q.fenv = 2.4f; q.fdec = 0.22f; q.res = 0.3f; q.a = 0.003f; q.d = 0.4f; q.s = 0.6f; q.r = 0.12f; q.gain = 0.47f; }
        { auto& q = add ("Piano","KEYS",ADD);        q.var = 0; q.a = 0.001f; q.d = 3.0f; q.s = 0; q.r = 0.22f; q.gain = 0.49f; }
        { auto& q = add ("Tine EP","KEYS",FM);       q.r1 = 1; q.i1 = 0.9f; q.d1 = 1.1f; q.c2 = 1; q.r2 = 14; q.i2 = 0.55f; q.d2 = 0.16f; q.mix2 = 0.35f; q.a = 0.001f; q.d = 2.6f; q.s = 0.04f; q.r = 0.28f; q.trem = 0.12f; q.tremHz = 4.6f; q.gain = 0.84f; }
        { auto& q = add ("Organ","KEYS",ADD);        q.var = 1; q.a = 0.004f; q.d = 0.1f; q.s = 1; q.r = 0.05f; q.vib = 0.06f; q.vibHz = 6.4f; q.trem = 0.08f; q.tremHz = 6.4f; q.gain = 0.53f; }
        { auto& q = add ("Strings","PAD",VA);        q.w2 = wSaw; q.det = 15; q.l2 = 1; q.noise = 0.015f; q.cut = 2600; q.fenv = 0.2f; q.fdec = 1; q.a = 0.28f; q.d = 0.8f; q.s = 0.85f; q.r = 0.75f; q.vib = 0.07f; q.vibHz = 5.4f; q.gain = 0.48f; }
        { auto& q = add ("Horns","BRASS",VA);        q.w2 = wTri; q.l2 = 0.7f; q.det = 4; q.cut = 750; q.fenv = 1.0f; q.fdec = 0.8f; q.track = 0.6f; q.a = 0.06f; q.d = 0.5f; q.s = 0.85f; q.r = 0.22f; q.vib = 0.04f; q.gain = 0.59f; }
        { auto& q = add ("Brass","BRASS",VA);        q.w2 = wSaw; q.det = 9; q.cut = 900; q.fenv = 2.2f; q.fdec = 0.35f; q.res = 0.15f; q.track = 0.6f; q.a = 0.035f; q.d = 0.4f; q.s = 0.8f; q.r = 0.16f; q.vib = 0.03f; q.gain = 0.56f; }
        { auto& q = add ("E Guitar","GUITAR",PLUCK); q.var = 1; q.a = 0.001f; q.d = 4; q.s = 0; q.r = 0.14f; q.gain = 0.79f; }
        { auto& q = add ("Clarinet","WIND",VA);      q.w1 = wSqr; q.pw = 0.5f; q.cut = 1500; q.track = 0.7f; q.fenv = 0.3f; q.noise = 0.012f; q.a = 0.045f; q.d = 0.2f; q.s = 0.9f; q.r = 0.12f; q.vib = 0.05f; q.gain = 0.38f; }
        { auto& q = add ("Flute","WIND",VA);         q.w1 = wSin; q.w2 = wTri; q.l2 = 0.35f; q.det = 2; q.noise = 0.07f; q.cut = 3200; q.track = 0.7f; q.a = 0.07f; q.d = 0.2f; q.s = 0.9f; q.r = 0.16f; q.vib = 0.14f; q.vibHz = 5.0f; q.trem = 0.08f; q.gain = 0.51f; }
        { auto& q = add ("Grand Piano","KEYS",ADD);  q.var = 2; q.a = 0.001f; q.d = 5; q.s = 0; q.r = 0.35f; q.gain = 0.39f; }
        { auto& q = add ("Retro EP","KEYS",FM);      q.r1 = 1; q.i1 = 1.7f; q.d1 = 0.7f; q.c2 = 1; q.r2 = 3; q.i2 = 0.5f; q.d2 = 0.5f; q.mix2 = 0.4f; q.fb = 0.15f; q.a = 0.002f; q.d = 1.7f; q.s = 0.05f; q.r = 0.16f; q.trem = 0.22f; q.tremHz = 5.6f; q.gain = 1.29f; }
        { auto& q = add ("Vox Ahh","VOICE",VOX);     q.var = 0; q.a = 0.16f; q.d = 0.4f; q.s = 0.9f; q.r = 0.5f; q.vib = 0.12f; q.vibHz = 5.3f; q.noise = 0.02f; q.gain = 0.74f; }
        { auto& q = add ("Vibraphone","MALLET",ADD); q.var = 3; q.a = 0.001f; q.d = 4; q.s = 0; q.r = 0.8f; q.trem = 0.3f; q.tremHz = 5.5f; q.gain = 0.93f; }
        { auto& q = add ("FM E-Piano","KEYS",FM);    q.r1 = 1; q.i1 = 1.25f; q.d1 = 1.6f; q.c2 = 1; q.r2 = 14; q.i2 = 1.1f; q.d2 = 0.3f; q.mix2 = 0.45f; q.a = 0.001f; q.d = 3.2f; q.s = 0; q.r = 0.3f; q.gain = 0.81f; }
        { auto& q = add ("Acoustic Gtr","GUITAR",PLUCK); q.var = 0; q.a = 0.0025f; q.d = 4; q.s = 0; q.r = 0.18f; q.gain = 1.05f; }
        { auto& q = add ("Harp","GUITAR",PLUCK);     q.var = 2; q.a = 0.0025f; q.d = 5; q.s = 0; q.r = 0.9f; q.gain = 1.05f; }
        { auto& q = add ("Buzz Organ","KEYS",ADD);   q.var = 4; q.a = 0.004f; q.d = 0.1f; q.s = 1; q.r = 0.06f; q.vib = 0.05f; q.vibHz = 6.0f; q.gain = 0.61f; }
        { auto& q = add ("Humming","VOICE",VOX);     q.var = 1; q.a = 0.12f; q.d = 0.4f; q.s = 0.9f; q.r = 0.35f; q.vib = 0.10f; q.vibHz = 4.9f; q.noise = 0.01f; q.gain = 0.64f; }
        { auto& q = add ("Sine","SYNTH",VA);         q.w1 = wSin; q.a = 0.01f; q.d = 0.3f; q.s = 0.95f; q.r = 0.3f; q.gain = 0.47f; }
        { auto& q = add ("FM Wow","SYNTH",FM);       q.r1 = 1; q.i1 = 3.4f; q.d1 = 0.55f; q.c2 = 1; q.r2 = 2; q.i2 = 1.6f; q.d2 = 0.9f; q.mix2 = 0.4f; q.fb = 0.3f; q.a = 0.006f; q.d = 1.2f; q.s = 0.45f; q.r = 0.3f; q.var = 1; q.gain = 0.64f; }
        { auto& q = add ("Robot","SYNTH",VOX);       q.var = 2; q.a = 0.006f; q.d = 0.2f; q.s = 0.95f; q.r = 0.12f; q.gain = 0.35f; }
        { auto& q = add ("Shutter","SYNTH",VA);      q.w2 = wSqr; q.l2 = 0.6f; q.det = 12; q.cut = 2400; q.fenv = 0.8f; q.fdec = 0.3f; q.res = 0.35f; q.a = 0.004f; q.d = 0.5f; q.s = 0.85f; q.r = 0.2f; q.trem = 1.0f; q.tremHz = -8; q.gain = 0.58f; }
        { auto& q = add ("Triangle","SYNTH",VA);     q.w1 = wTri; q.a = 0.006f; q.d = 0.3f; q.s = 0.9f; q.r = 0.25f; q.gain = 0.76f; }
        { auto& q = add ("Square","SYNTH",VA);       q.w1 = wSqr; q.cut = 4200; q.a = 0.005f; q.d = 0.3f; q.s = 0.85f; q.r = 0.2f; q.gain = 0.38f; }
        { auto& q = add ("Saw Square","SYNTH",VA);   q.w2 = wSqr; q.st2 = -12; q.l2 = 0.7f; q.det = 7; q.cut = 3000; q.fenv = 0.7f; q.a = 0.006f; q.d = 0.5f; q.s = 0.8f; q.r = 0.3f; q.gain = 0.44f; }
        { auto& q = add ("Ocean","PAD",NOISE);       q.a = 0.7f; q.d = 1; q.s = 1; q.r = 1.6f; q.gain = 2.12f; }
        return v;
    }();
    return p;
}
constexpr int numFactorySounds = 28, sampleSound = 28;                      // 28 = sample enregistre

struct Sample { std::vector<float> data; double rate = 48000; float root = 60.0f; };

// reglages communs a toutes les voix d'un synthe
struct SynthCtl { float bend = 0, vibDepth = 0, vibHz = 5.5f, glide = 0, atk = -1, dec = -1, sus = -1, rel = -1, bpm = 120; bool stereo = true; const Sample* smp = nullptr; };

inline float blep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct Voice
{
    const Patch* p = nullptr;
    int note = -1, age = 0, group = 0; bool on = false, held = false, bass = false;
    float vel = 1, pitch = 60, target = 60, env = 0, sr = 48000, t = 0, fe = 0, lfo = 0, trL = 0, pan = 0;
    int stage = 0;
    float ph[10] {}, amp[10] {}, dk[10] {}, fb1 = 0;
    float ic1[2] {}, ic2[2] {}, bp[3][2] {}, dc = 0, dcx = 0;
    std::vector<float> dl; int dlN = 0, dlP = 0; float dlF = 0, ap = 0, apx = 0;
    double sp = 0;
    Rng rng;

    void prepare (float s) { sr = s; dl.assign ((size_t) (s / 18.0f) + 8, 0.0f); on = false; }

    void start (const Patch& pa, int n, float v, int grp, bool isBass, float from, const SynthCtl& c)
    {
        p = &pa; note = n; vel = v; group = grp; bass = isBass; target = (float) n; pitch = c.glide > 0.0f && from > 0 ? from : (float) n;
        on = held = true; stage = 0; t = 0; fe = 1; age = 0; dc = dcx = 0; fb1 = 0; sp = 0;
        const bool soft = env > 0.001f; if (! soft) env = 0;
        for (auto& x : ic1) x = 0; for (auto& x : ic2) x = 0; for (auto& b : bp) b[0] = b[1] = 0;
        pan = c.stereo && ! bass ? 0.35f * std::sin ((float) n * 2.4f) : 0.0f;
        for (auto& x : ph) x = 0.5f + 0.5f * rng();
        if (pa.eng == FM || pa.w1 == wSin) for (auto& x : ph) x = 0;
        const float f0 = midiHz ((float) n);
        if (pa.eng == ADD) setupAdd (f0);
        if (pa.eng == PLUCK) setupPluck (f0);
    }
    void setupAdd (float f0)
    {
        for (int k = 0; k < 10; ++k)
        {
            const float h = (float) (k + 1);
            switch (p->var)
            {
                case 0: case 2:                                             // pianos : partiels inharmoniques, aigus qui meurent vite, brillance selon la velocite
                {
                    const float bright = (p->var == 2 ? 0.72f : 0.62f) + 0.2f * vel;
                    const float reg = juce::jlimit (0.35f, 1.0f, 1.0f - (f0 - 120.0f) / 3200.0f);
                    amp[k] = std::pow (bright * reg + 0.05f, (float) k * 0.85f) * (k == 6 ? 0.35f : 1.0f);
                    const float base = (p->var == 2 ? 5.2f : 3.0f) * std::pow (261.0f / f0, 0.55f);
                    dk[k] = std::exp (-1.0f / (sr * base / (1.0f + 0.55f * (float) k)));
                    break;
                }
                case 1: { static const float d[9] = { 0.75f,0.55f,0.8f,0.5f,0.0f,0.32f,0.0f,0.22f,0.0f }; amp[k] = k < 9 ? d[k] : 0; dk[k] = 1; break; }
                case 3: { static const float r[4] = { 1.0f, 0.28f, 0.10f, 0.05f }; static const float q[4] = { 4.0f, 1.1f, 0.35f, 0.12f };
                          amp[k] = k < 4 ? r[k] * (k ? 0.4f + 0.6f * vel : 1.0f) : 0; dk[k] = k < 4 ? std::exp (-1.0f / (sr * q[k] * std::pow (261.0f / f0, 0.4f))) : 1; break; }
                default: amp[k] = 0.8f / std::pow (h, 0.55f) * (k % 2 ? 0.85f : 1.0f); dk[k] = 1; break;
            }
        }
    }
    float ratio (int k) const
    {
        static const float org[9] = { 0.5f, 1.5f, 1, 2, 3, 4, 5, 6, 8 }, vb[4] = { 1, 3.99f, 9.2f, 10.6f };
        const float h = (float) (k + 1);
        switch (p->var) { case 1: return k < 9 ? org[k] : 1.0f; case 3: return k < 4 ? vb[k] : 1.0f; case 4: return h; default: return h * std::sqrt (1.0f + 0.00042f * h * h); }
    }
    void setupPluck (float f0)
    {
        const float len = sr / juce::jmax (20.0f, f0) - (p->var == 2 ? -0.29f : -0.4f);
        dlN = juce::jlimit (8, (int) dl.size() - 2, (int) len); dlF = len - (float) dlN; dlP = 0; ap = apx = 0;
        const float br = p->var == 2 ? 0.35f : p->var == 1 ? 0.6f : 0.75f; float lp = 0;
        const int pick = juce::jmax (2, (int) ((float) dlN * (p->var == 1 ? 0.22f : p->var == 2 ? 0.4f : 0.14f)));
        for (int i = 0; i < dlN; ++i) { lp += (rng() - lp) * (br * (0.45f + 0.55f * vel)); dl[(size_t) i] = lp; }
        float last = 0; std::array<float, 4096> tmp {}; const int m = juce::jmin (dlN, 4096);
        for (int i = 0; i < m; ++i) tmp[(size_t) i] = dl[(size_t) i] - dl[(size_t) ((i + pick) % dlN)];
        for (int i = 0; i < m; ++i) { last += tmp[(size_t) i]; dl[(size_t) i] = tmp[(size_t) i]; }
        last /= (float) m; for (int i = 0; i < m; ++i) dl[(size_t) i] = (dl[(size_t) i] - last) * 1.1f;
    }
    void release() { held = false; stage = 3; }
    void kill() { on = false; env = 0; }

    static float osc (Wave w, float& ph, float dt, float pw)
    {
        ph += dt; if (ph >= 1.0f) ph -= 1.0f;
        switch (w)
        {
            case wSaw: return 2.0f * ph - 1.0f - blep (ph, dt);
            case wSqr: { float q = ph - pw; if (q < 0) q += 1.0f; return (ph < pw ? 1.0f : -1.0f) + blep (ph, dt) - blep (q, dt) + (1.0f - 2.0f * pw); }
            case wTri: { const float x = std::abs (2.0f * ph - 1.0f); return 1.6f * (x - 0.5f) - 0.0f; }
            case wSin: return fastSin (ph);
            default: return 0.0f;
        }
    }

    void render (float* L, float* R, int n, const SynthCtl& c)
    {
        if (! on) return;
        const auto& q = *p;
        const float A = juce::jmax (0.0008f, c.atk >= 0 ? c.atk : q.a), D = juce::jmax (0.004f, c.dec >= 0 ? c.dec : q.d),
                    S = c.sus >= 0 ? c.sus : q.s, Rl = juce::jmax (0.004f, c.rel >= 0 ? c.rel : q.r);
        const float ka = 1.0f / (A * sr), kd = 1.0f - std::exp (-3.2f / (D * sr)), kr = 1.0f - std::exp (-4.5f / (Rl * sr)), kf = 1.0f - std::exp (-1.0f / (q.fdec * sr));
        const float natural = (q.eng == ADD && (q.var == 0 || q.var == 2 || q.var == 3)) || q.eng == PLUCK ? 1.0f : 0.0f;   // son qui meurt de lui-meme
        // hauteur (bloc de 32 echantillons)
        if (c.glide > 0.0f) pitch += (target - pitch) * (1.0f - std::exp (-(float) n / (sr * c.glide * 0.35f))); else pitch = target;
        lfo += q.vibHz * (float) n / sr; if (lfo > 1) lfo -= 1.0f;
        const float vibOn = juce::jmin (1.0f, t / 0.5f);
        const float pn = pitch + c.bend + q.vib * 0.5f * vibOn * fastSin (lfo) + c.vibDepth * fastSin (lfo * 1.0f);
        const float f0 = midiHz (pn), dt = juce::jmin (0.45f, f0 / sr);
        const float thz = q.tremHz < 0 ? c.bpm / 60.0f * 4.0f : q.tremHz;    // « Shutter » : volet en doubles croches au tempo
        const float gL = std::sqrt (0.5f * (1.0f - pan)) * 1.414f, gR = std::sqrt (0.5f * (1.0f + pan)) * 1.414f;
        // filtre (VA)
        const float cut = juce::jlimit (40.0f, sr * 0.45f, q.cut * std::exp2 (q.track * (pn - 60.0f) / 12.0f + q.fenv * fe * (0.55f + 0.45f * vel)));
        const float g = std::tan (3.14159f * cut / sr), k = 2.0f - 1.9f * q.res, a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float det = std::exp2 (q.det / 1200.0f), dtB = dt * std::exp2 (q.st2 / 12.0f);
        // formants
        static const float fm[3][3] = { { 730, 1150, 2650 }, { 280, 950, 2300 }, { 520, 1650, 2500 } }, fg[3][3] = { { 1, 0.55f, 0.28f }, { 1, 0.12f, 0.05f }, { 1, 0.8f, 0.5f } };
        float bf[3] {}, bq[3] {};
        if (q.eng == VOX) for (int j = 0; j < 3; ++j)
        {
            float ff = fm[q.var][j];
            if (q.var == 2) ff *= 1.0f + 0.35f * fastSin (t * 1.7f + (float) j * 0.3f);
            bf[j] = std::tan (3.14159f * juce::jmin (ff, sr * 0.4f) / sr); bq[j] = q.var == 1 ? 0.22f : 0.13f;
        }
        if (q.eng == NOISE) { bf[0] = std::tan (3.14159f * juce::jlimit (60.0f, sr * 0.4f, f0 * 1.0f) / sr); bf[1] = std::tan (3.14159f * juce::jlimit (60.0f, sr * 0.4f, f0 * 2.0f) / sr); bq[0] = 0.012f; bq[1] = 0.02f; }
        float ratioDt[10]; if (q.eng == ADD) for (int j = 0; j < 10; ++j) { ratioDt[j] = dt * ratio (j); if (ratioDt[j] > 0.45f) ratioDt[j] = 0; }
        const float e1 = std::exp (-t / q.d1), e2 = std::exp (-t / q.d2);
        const float wow = q.var == 1 && q.eng == FM ? 0.55f + 0.45f * fastSin (t * 1.1f + 0.75f) : 1.0f;
        const float velG = 0.35f + 0.65f * vel, out = q.gain * velG * (bass ? 1.25f : 1.0f) * 0.26f;

        for (int i = 0; i < n; ++i)
        {
            if (stage == 0) { env += ka; if (env >= 1.0f) { env = 1.0f; stage = 1; } }
            else if (stage == 1) { if (natural == 0.0f || c.dec >= 0) env += (S - env) * kd; }
            else { env -= env * kr; if (env < 0.0004f) { kill(); return; } }
            fe -= fe * kf;
            float l = 0, r = 0;
            switch (q.eng)
            {
                case VA:
                {
                    const float n1 = q.noise > 0 ? rng() * q.noise : 0.0f;
                    l = osc (q.w1, ph[0], dt, q.pw) + n1; r = l;
                    if (q.w2 != wOff) { l += q.l2 * osc (q.w2, ph[1], juce::jmin (0.45f, dtB * det), q.pw); r += q.l2 * osc (q.w2, ph[2], juce::jmin (0.45f, dtB / det), q.pw); }
                    if (q.sub > 0) { const float s = q.sub * osc (wSin, ph[3], dt * 0.5f, 0.5f); l += s; r += s; }
                    if (! c.stereo || bass) l = r = 0.5f * (l + r);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float& x = ch ? r : l;
                        const float v3 = x - ic2[ch], v1 = a1 * ic1[ch] + a2 * v3, v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
                        ic1[ch] = 2.0f * v1 - ic1[ch]; ic2[ch] = 2.0f * v2 - ic2[ch]; x = v2;
                    }
                    break;
                }
                case FM:
                {
                    const float idx = (0.3f + 0.7f * vel);
                    ph[1] += dt * q.r1; if (ph[1] >= 1) ph[1] -= std::floor (ph[1]);
                    ph[0] += dt; if (ph[0] >= 1) ph[0] -= 1;
                    const float m = fastSin (ph[1] + fb1 * q.fb); fb1 = m;
                    float s = fastSin (ph[0] + m * q.i1 * e1 * idx * wow * 0.32f);
                    if (q.mix2 > 0)
                    {
                        ph[3] += juce::jmin (0.49f, dt * q.r2); if (ph[3] >= 1) ph[3] -= std::floor (ph[3]);
                        ph[2] += dt * q.c2; if (ph[2] >= 1) ph[2] -= std::floor (ph[2]);
                        s = s * (1.0f - q.mix2) + q.mix2 * fastSin (ph[2] + 0.1f + fastSin (ph[3]) * q.i2 * e2 * idx * 0.32f);
                    }
                    l = r = s * 1.25f; break;
                }
                case ADD:
                {
                    float s = 0, sr_ = 0;
                    for (int j = 0; j < 10; ++j)
                    {
                        if (ratioDt[j] <= 0) continue;
                        ph[j] += ratioDt[j]; if (ph[j] >= 1) ph[j] -= 1;
                        amp[j] *= dk[j];
                        const float x = fastSin (ph[j]) * amp[j]; s += x; sr_ += (j & 1) ? x * 0.75f : x;
                    }
                    if (q.var == 4) { s = std::tanh (s * 0.9f); sr_ = std::tanh (sr_ * 0.9f); s *= 1.5f; sr_ *= 1.5f; }
                    else if (q.var != 1 && t < 0.02f) { const float hit = rng() * 0.18f * vel * (1.0f - t / 0.02f); s += hit; sr_ += hit; }
                    l = s * 0.62f; r = (c.stereo ? sr_ * 1.06f : s) * 0.62f; break;
                }
                case PLUCK:
                {
                    const int j = (dlP + 1) % dlN;
                    const float x0 = dl[(size_t) dlP], x1 = dl[(size_t) j];
                    const float damp = q.var == 1 ? 0.5f : q.var == 2 ? 0.28f : 0.42f;
                    float y = (x0 * (1.0f - damp) + x1 * damp) * (q.var == 1 ? 0.9985f : q.var == 2 ? 0.9982f : 0.9982f);
                    const float apC = (1.0f - dlF) / (1.0f + dlF); const float z = apC * (y - ap) + apx; apx = y; ap = z;
                    dl[(size_t) dlP] = z; dlP = j;
                    float s = x0;
                    if (q.var == 1) { s = std::tanh (s * 1.9f) * 0.75f; }
                    else { // caisse : deux resonances
                        for (int b = 0; b < 2; ++b) { const float gg = b ? 0.026f : 0.0135f; bp[b][0] += gg * (s - bp[b][1] - bp[b][0] * 0.25f); bp[b][1] += gg * bp[b][0]; s += bp[b][0] * (q.var == 0 ? 0.28f : 0.12f); } }
                    l = r = q.var == 1 ? s * 1.5f : std::tanh (s * 1.5f) * 1.3f; break;
                }
                case VOX:
                {
                    const float src = (q.var == 2 ? osc (wSqr, ph[0], dt, 0.3f) : osc (wSaw, ph[0], dt, 0.5f) * 0.6f + 0.6f * osc (wSaw, ph[1], dt * 1.004f, 0.5f)) + rng() * q.noise;
                    float s = 0;
                    for (int j = 0; j < 3; ++j)
                    {
                        const float gg = bf[j], kk = bq[j] * 2.0f, aa = 1.0f / (1.0f + gg * (gg + kk));
                        const float v3 = src - bp[j][1], v1 = aa * bp[j][0] + gg * aa * v3, v2 = bp[j][1] + gg * v1;
                        bp[j][0] = 2 * v1 - bp[j][0]; bp[j][1] = 2 * v2 - bp[j][1];
                        s += v1 * kk * fg[q.var][j] * 2.1f;
                    }
                    l = r = s + (q.var == 1 ? fastSin (ph[0]) * 0.45f : src * 0.04f); break;
                }
                case NOISE:
                {
                    const float w = rng(); float s = 0;
                    for (int j = 0; j < 2; ++j)
                    {
                        const float gg = bf[j], kk = bq[j] * 2.0f, aa = 1.0f / (1.0f + gg * (gg + kk));
                        const float v3 = w - bp[j][1], v1 = aa * bp[j][0] + gg * aa * v3, v2 = bp[j][1] + gg * v1;
                        bp[j][0] = 2 * v1 - bp[j][0]; bp[j][1] = 2 * v2 - bp[j][1]; s += v1 * (j ? 0.10f : 0.22f);
                    }
                    const float sw = 0.5f + 0.5f * fastSin (t * 0.13f);       // ressac
                    ic1[0] += (0.02f + 0.16f * sw) * (w - ic1[0]); ic1[1] += (0.02f + 0.16f * (1 - sw)) * (rng() - ic1[1]);
                    l = s + ic1[0] * 0.14f * (0.3f + sw); r = s + ic1[1] * 0.14f * (1.3f - sw); break;
                }
                case SMP:
                {
                    if (c.smp == nullptr || c.smp->data.size() < 8) { kill(); return; }
                    const auto& d = c.smp->data; const int ip = (int) sp; if (ip + 1 >= (int) d.size()) { kill(); return; }
                    const float fr = (float) (sp - ip); l = r = (d[(size_t) ip] + (d[(size_t) ip + 1] - d[(size_t) ip]) * fr) * 2.2f;
                    sp += std::exp2 ((pn - c.smp->root) / 12.0f) * c.smp->rate / sr; break;
                }
            }
            float tr = 1.0f;
            if (q.trem > 0)
            {
                trL += thz / sr; if (trL > 1) trL -= 1;
                if (q.tremHz < 0) { const float tg = trL < 0.55f ? 1.0f : 0.06f; fb1 += (tg - fb1) * 0.006f; tr = fb1; }
                else tr = 1.0f - q.trem * (0.5f + 0.5f * fastSin (trL));
            }
            const float e = env * out * tr;
            L[i] += l * e * gL; R[i] += r * e * gR;
        }
        t += (float) n / sr; ++age;
    }
};

class Synth
{
public:
    static constexpr int numVoices = 18;
    SynthCtl ctl;
    void prepare (float sr) { for (auto& v : voices) v.prepare (sr); last = -1; }
    void setPatch (int s)
    {
        static const Patch smp = [] { Patch q { "Sample","USER",SMP }; q.a = 0.002f; q.d = 1; q.s = 1; q.r = 0.12f; q.gain = 1; return q; }();
        patch = s >= numFactorySounds ? &smp : &patches()[(size_t) juce::jlimit (0, numFactorySounds - 1, s)];
    }
    void noteOn (int note, float vel, int group = 0, bool bass = false)
    {
        Voice* v = nullptr; float lo = 1e9f;
        for (auto& x : voices) if (! x.on) { v = &x; break; }
        if (v == nullptr) for (auto& x : voices) { const float sc = x.env + (x.held ? 10.0f : 0.0f) - (float) x.age * 1e-6f; if (sc < lo) { lo = sc; v = &x; } }
        v->start (*patch, note, vel, group, bass, last, ctl);
        if (! bass) last = (float) note;
    }
    void noteOff (int note, int group = -1) { for (auto& v : voices) if (v.on && v.held && v.note == note && (group < 0 || v.group == group)) v.release(); }
    void groupOff (int g) { for (auto& v : voices) if (v.on && v.held && v.group == g) v.release(); }
    void allOff() { for (auto& v : voices) if (v.on && v.held) v.release(); }
    void panic() { for (auto& v : voices) v.kill(); }
    bool active() const { for (auto& v : voices) if (v.on) return true; return false; }
    // gA / gB : niveaux des groupes 1 et 2 (passage d'un accord a l'autre)
    void render (float* L, float* R, float* bL, float* bR, int n, float gA = 1, float gB = 1)
    {
        for (auto& v : voices)
        {
            if (! v.on) continue;
            const float g = v.group == 1 ? gA : v.group == 2 ? gB : 1.0f;
            if (g == 1.0f) v.render (v.bass ? bL : L, v.bass ? bR : R, n, ctl);
            else
            {
                float tl[32] {}, tr[32] {}; v.render (tl, tr, n, ctl);
                float* a = v.bass ? bL : L; float* b = v.bass ? bR : R;
                for (int i = 0; i < n; ++i) { a[i] += tl[i] * g; b[i] += tr[i] * g; }
            }
        }
    }
    std::array<Voice, numVoices> voices;
    const Patch* patch = &patches()[0];
    float last = -1;
};
} // namespace hc
