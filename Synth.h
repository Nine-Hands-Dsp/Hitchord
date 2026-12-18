#pragma once
#include <juce_core/juce_core.h>
#include "Bank.h"
#include <cmath>
#include <vector>
#include <array>
#include <memory>

//==============================================================================
// Hitchord : moteur sonore hybride (analogique, FM, additif, corde pincee, formants, bruit, sample).
// 28 sons synthetises, puis instruments echantillonnes et nappes (Bank.h).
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

enum Eng : uint8_t { VA, FM, ADD, PLUCK, VOX, NOISE, SMP, MS, LAD };
enum Wave : uint8_t { wSaw, wSqr, wTri, wSin, wOff, wSync };

struct Layer { int bank = -1; float gain = 1, st = 0, cents = 0, in = 0, hz = 0, dep = 0, ph = 0; };   // in : entree retardee (s) ; hz / dep : respiration du niveau

struct Vco { Wave w = wOff; float st = 0, cents = 0, lvl = 0; bool pair = false; float pwm = 0; int uni = 1; };     // pair : deux oscillateurs desaccordes de part et d'autre, un a gauche, un a droite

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
    Layer lay[3]; float velCut = 0, mvHz = 0, mvOct = 0, frise = 0; bool autoPan = false;   // banques : brillance selon la velocite (oct.), mouvement lent du filtre, montee du filtre (s)
    Vco vco[4]; float drive = 1, sat = 0, bus = 0, fsus = 0, grow = 0, hiss = 0, ring = 0, ringR = 1, drop = 0, dropT = 0.1f, chopHz = 0, chop = 0, shHz = 0, shOct = 0,   // souffle ; anneau (dose, rapport) ; chute de hauteur ; hachage ; filtre en paliers aleatoires
          phas = 0, phasHz = 0.1f, vow = 0, vowHz = 0.1f, crush = 0;                                                                    // etage d'accord : phaser, voyelles, echantillonnage reduit
    int flt = 0, vowA = 0, vowB = 0;                                        // filtre : 0 passe-bas 24 dB, 1 passe-bas 12 dB, 2 passe-bande, 3 passe-haut ; voyelles : 0 a, 1 o, 2 i, 3 ou
    float ens = 0, weight = 0, pres = 0, tone = 14000;                // analogique : attaque du filtre en echelle, saturation par voix, colle sur l'accord, maintien de l'enveloppe de filtre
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

        // ---- instruments echantillonnes (CC0) et nappes (Bank.h) : trois couches au plus, filtre et melange qui evoluent lentement
        struct Ly { int b; float g, st; float cents = 0, in = 0, hz = 0, dep = 0, ph = 0; };
        auto ms = [&] (const char* n, const char* c, std::initializer_list<Ly> l, float a, float d, float s, float r, float gain) -> Patch&
        { auto& q = add (n, c, MS); int i = 0; for (auto& y : l) q.lay[i++] = { y.b, y.g, y.st, y.cents, y.in, y.hz, y.dep, y.ph }; q.a = a; q.d = d; q.s = s; q.r = r; q.gain = gain; return q; };
        ms ("Concert Grand","KEYS",{ { bGrand, 1, 0 } }, 0.001f, 1, 1, 0.28f, 1.378f).velCut = 1.2f;
        { auto& q = ms ("Felt Piano","KEYS",{ { bFelt, 1, 0 } }, 0.004f, 1, 1, 0.45f, 1.534f); q.cut = 2300; q.track = 0.5f; q.velCut = 1.4f; }
        { auto& q = ms ("Suitcase EP","KEYS",{ { bRhodes, 1, 0 } }, 0.001f, 1, 1, 0.25f, 1.077f); q.cut = 7000; q.velCut = 1.5f; q.trem = 0.22f; q.tremHz = 4.2f; q.autoPan = true; }
        ms ("FM Crystal EP","KEYS",{ { bTx, 1, 0 } }, 0.001f, 1, 1, 0.3f, 1.161f).velCut = 1.0f;
        ms ("Hand Chimes","MALLET",{ { bChime, 1, 0 } }, 0.001f, 1, 1, 1.4f, 1.339f).velCut = 1.0f;
        { auto& q = ms ("String Section","PAD",{ { bStr, 1, 0 }, { bEns, 0.35f, 0, 4, 0.3f } }, 0.16f, 1, 1, 0.7f, 0.805f); q.cut = 7500; q.velCut = 1.2f; }
        ms ("Chapel Organ","KEYS",{ { bOrgan, 1, 0 } }, 0.03f, 1, 1, 0.5f, 0.837f);
        { auto& q = ms ("Glass Harp","AMBIENT",{ { bGlass, 1, 12 }, { bFzGlass, 0.45f, 0, 0, 1.5f } }, 0.35f, 1, 1, 2.2f, 1.066f); q.cut = 9000; }
        { auto& q = ms ("Bowed Vibes","AMBIENT",{ { bBow, 1, 0 }, { bFzBow, 0.5f, 12, 0, 1.2f, 0.11f, 0.6f } }, 0.25f, 1, 1, 2.0f, 0.562f); q.cut = 8000; }
        // ambient
        { auto& q = ms ("Aurora","AMBIENT",{ { bSilk, 1, 0 }, { bAir, 0.5f, 12, 0, 1.5f, 0.07f, 0.7f }, { bCrystal, 0.22f, 12, 0, 2.5f, 0.11f, 0.9f, 0.4f } }, 0.9f, 2, 1, 3.0f, 0.651f); q.cut = 2400; q.mvHz = 0.06f; q.mvOct = 0.9f; }
        { auto& q = ms ("Velvet Drift","AMBIENT",{ { bWarm, 1, 0, -4 }, { bWarm, 0.7f, 0, 7, 0, 0.09f, 0.6f }, { bDeep, 0.5f, 0 } }, 0.6f, 2, 1, 2.4f, 0.562f); q.cut = 1300; q.track = 0.5f; q.mvHz = 0.08f; q.mvOct = 0.6f; }
        { auto& q = ms ("Analog Dusk","AMBIENT",{ { bSilk, 1, 0, -5 }, { bSilk, 0.55f, -12, 5, 0, 0.13f, 0.4f }, { bHollow, 0.4f, 0, 0, 0.5f, 0.10f, 0.8f, 0.5f } }, 0.35f, 2.5f, 0.75f, 1.8f, 0.640f); q.cut = 1700; q.fenv = 0.9f; q.fdec = 1.8f; q.res = 0.25f; q.mvHz = 0.11f; q.mvOct = 0.4f; }
        { auto& q = ms ("Halo Choir","AMBIENT",{ { bAah, 1, 0 }, { bOoh, 1, 0, 0, 0, 0.08f, 0.9f }, { bAir, 0.22f, 12, 0, 1.0f } }, 0.7f, 1, 1, 2.6f, 0.507f); q.cut = 6000; q.mvHz = 0.05f; q.mvOct = 0.5f; }
        { auto& q = ms ("Night Voices","AMBIENT",{ { bOoh, 1, 0 }, { bOoh, 0.5f, -12, 6, 0.8f }, { bFzGlass, 0.3f, 12, 0, 2, 0.06f, 0.9f } }, 1.0f, 1, 1, 3.2f, 0.475f); q.cut = 3200; }
        { auto& q = ms ("Frozen Grand","AMBIENT",{ { bFzGrand, 1, 0 }, { bFzGrand, 0.4f, 12, 0, 1.5f, 0.09f, 0.8f } }, 0.8f, 1, 1, 3.5f, 0.644f); q.cut = 5200; q.mvHz = 0.07f; q.mvOct = 0.6f; }
        { auto& q = ms ("Felt and Fog","AMBIENT",{ { bFelt, 1, 0 }, { bFzFelt, 0.5f, 0, 0, 2.0f, 0.1f, 0.4f }, { bAir, 0.16f, 12, 0, 3.0f } }, 0.004f, 1, 1, 2.2f, 1.154f); q.cut = 3000; q.velCut = 1.0f; }
        { auto& q = ms ("Tine Cloud","AMBIENT",{ { bRhodes, 1, 0 }, { bFzRhodes, 0.5f, 0, 0, 1.2f, 0.12f, 0.5f }, { bSilk, 0.12f, 12, 0, 2.5f } }, 0.002f, 1, 1, 2.0f, 0.949f); q.cut = 5000; q.velCut = 1.0f; q.trem = 0.2f; q.tremHz = 3.1f; q.autoPan = true; }
        { auto& q = ms ("Cathedral","AMBIENT",{ { bPipes, 1, 0 }, { bOrgan, 0.5f, 12, 0, 0.6f }, { bAah, 0.35f, 0, 0, 1.5f, 0.07f, 0.6f } }, 0.3f, 1, 1, 2.8f, 0.548f); q.cut = 5200; q.mvHz = 0.05f; q.mvOct = 0.4f; }
        { auto& q = ms ("Northern Strings","AMBIENT",{ { bFzStr, 1, 0 }, { bEns, 0.6f, 0, 5, 0.6f, 0.08f, 0.5f }, { bEns, 0.28f, 12, -5, 2, 0.06f, 0.8f, 0.5f } }, 0.8f, 1, 1, 2.8f, 0.586f); q.cut = 3600; q.mvHz = 0.06f; q.mvOct = 0.7f; }
        { auto& q = ms ("Deep Orbit","AMBIENT",{ { bDeep, 1, 0 }, { bFifth, 0.5f, 0, 0, 1.2f, 0.07f, 0.8f }, { bMetal, 0.14f, 12, 0, 3, 0.09f, 1.0f, 0.3f } }, 0.9f, 2, 1, 3.6f, 0.541f); q.cut = 900; q.track = 0.6f; q.res = 0.3f; q.mvHz = 0.045f; q.mvOct = 1.3f; }
        { auto& q = ms ("Nebula","AMBIENT",{ { bMetal, 1, 0 }, { bFifth, 0.7f, 0, 0, 0.8f, 0.10f, 0.7f }, { bAir, 0.45f, 0, 0, 1.5f, 0.06f, 0.8f, 0.5f } }, 0.8f, 1, 1, 3.4f, 0.517f); q.cut = 2800; q.mvHz = 0.07f; q.mvOct = 1.0f; }
        { auto& q = ms ("Solar Wind","AMBIENT",{ { bAir, 1, 0 }, { bFzStr, 0.5f, 12, 0, 1.5f, 0.07f, 0.8f }, { bCrystal, 0.2f, 24, 0, 2.5f, 0.13f, 1.0f } }, 1.4f, 1, 1, 4.0f, 0.629f); q.cut = 3400; q.res = 0.2f; q.mvHz = 0.04f; q.mvOct = 1.2f; }
        { auto& q = ms ("Replicant Brass","AMBIENT",{ { bSilk, 1, 0, -6 }, { bSilk, 1, 0, 6 }, { bWarm, 0.5f, -12 } }, 0.22f, 2, 0.8f, 1.6f, 0.483f); q.cut = 480; q.track = 0.5f; q.fenv = 2.3f; q.fdec = 2.4f; q.frise = 0.45f; q.res = 0.2f; q.velCut = 0.8f; q.vib = 0.06f; q.vibHz = 5.0f; }
        { auto& q = ms ("Crystal Dawn","AMBIENT",{ { bChime, 1, 0 }, { bCrystal, 0.6f, 0, 0, 0.8f, 0.11f, 0.5f }, { bOoh, 0.5f, 0, 0, 1.6f } }, 0.002f, 1, 1, 3.0f, 0.744f); q.cut = 9000; q.velCut = 0.8f; }
        { auto& q = ms ("Tape Memory","AMBIENT",{ { bEns, 1, 0 }, { bHollow, 0.6f, 0, 8, 0, 0.14f, 0.6f }, { bFzFelt, 0.35f, 12, 0, 1.0f } }, 0.18f, 2, 0.85f, 1.4f, 0.618f); q.cut = 2000; q.vib = 0.16f; q.vibHz = 0.7f; q.mvHz = 0.2f; q.mvOct = 0.3f; }
        // ---- analogiques epais : trois a quatre groupes d'oscillateurs, filtre en echelle non lineaire a 24 dB (Analog.h)
        auto an = [&] (const char* n, std::initializer_list<Vco> o, float cut, float res, float drive, float a, float r) -> Patch&
        { auto& q = add (n, "ANALOG", LAD); int i = 0; for (auto& y : o) q.vco[i++] = y; q.cut = cut; q.res = res; q.drive = drive; q.a = a; q.d = 1.5f; q.s = 1; q.r = r; q.track = 0.35f; q.velCut = 0.5f; q.mvHz = 0.07f; q.mvOct = 0.3f; return q; };
        { auto& q = an ("Ladder Pad", { { wSaw, 0, 14, 0.8f, true, 0.0f, 2 }, { wSaw, -12, 7, 0.8f, true, 0.0f, 1 } }, 820, 0.36f, 1.3f, 0.4f, 1.7f); q.fenv = 1.9f; q.frise = 0.7f; q.fdec = 2.6f; q.fsus = 0.55f; q.ens = 0.3f; q.weight = 3.0f; q.gain = 0.1605f; }
        { auto& q = an ("Monolith", { { wSqr, -12, 2, 1.0f, true, 0.0f, 1 }, { wSqr, 0, 2, 0.5f, false, 0.0f, 1 }, { wSqr, -24, 0, 0.9f, false, 0.0f, 1 } }, 460, 0.05f, 0.8f, 0.12f, 1.4f); q.fenv = 0.0f; q.frise = 0.1f; q.fdec = 1.0f; q.fsus = 1.0f; q.weight = 5.0f; q.mvOct = 0.0f; q.velCut = 0.3f; q.gain = 0.1005f; }
        { auto& q = an ("Velour", { { wTri, 0, 6, 1.0f, true, 0.0f, 1 }, { wTri, 12, 9, 0.4f, true, 0.0f, 1 }, { wTri, -12, 3, 0.7f, true, 0.0f, 1 } }, 1500, 0.0f, 0.5f, 1.1f, 2.8f); q.fenv = 0.0f; q.frise = 1.0f; q.fdec = 1.0f; q.fsus = 1.0f; q.flt = 1; q.hiss = 0.1f; q.ens = 1.0f; q.mvHz = 0.1f; q.mvOct = 0.5f; q.gain = 0.2750f; }
        { auto& q = an ("Slow Titan", { { wSaw, 0, 20, 0.9f, true, 0.0f, 3 }, { wSaw, -12, 9, 0.9f, true, 0.0f, 1 }, { wSqr, -24, 0, 0.4f, false, 0.0f, 1 } }, 170, 0.62f, 1.6f, 0.4f, 3.0f); q.fenv = 4.7f; q.frise = 4.2f; q.fdec = 7.0f; q.fsus = 0.75f; q.weight = 3.0f; q.mvHz = 0.05f; q.mvOct = 0.4f; q.gain = 0.1812f; }
        { auto& q = an ("Amber Strings", { { wSaw, 0, 17, 0.8f, true, 0.0f, 3 }, { wSaw, 12, 11, 0.8f, true, 0.0f, 2 } }, 420, 0.0f, 0.6f, 0.35f, 1.2f); q.fenv = 0.0f; q.frise = 0.5f; q.fdec = 1.0f; q.fsus = 1.0f; q.flt = 3; q.ens = 1.2f; q.pres = 3.0f; q.vib = 0.05f; q.mvOct = 0.1f; q.gain = 0.2718f; }
        { auto& q = an ("Fat Poly", { { wSaw, 0, 13, 0.9f, true, 0.0f, 2 }, { wSqr, -12, 5, 0.8f, true, 0.0f, 1 }, { wTri, -24, 0, 0.5f, false, 0.0f, 1 } }, 300, 0.45f, 2.0f, 0.002f, 0.35f); q.fenv = 4.2f; q.frise = 0.0f; q.fdec = 0.26f; q.fsus = 0.04f; q.weight = 4.0f; q.d = 0.9f; q.s = 0.22f; q.velCut = 1.0f; q.mvOct = 0.05f; q.gain = 0.2090f; }
        { auto& q = an ("Pulse Choir", { { wSqr, 0, 8, 0.9f, true, 1.0f, 2 }, { wSqr, -12, 5, 0.5f, true, 0.8f, 1 } }, 5000, 0.0f, 0.7f, 0.6f, 1.8f); q.fenv = 0.0f; q.frise = 1.0f; q.fdec = 1.0f; q.fsus = 1.0f; q.flt = 1; q.vow = 0.95f; q.vowA = 0; q.vowB = 3; q.vowHz = 0.16f; q.ens = 0.7f; q.mvOct = 0.1f; q.gain = 0.1280f; }
        { auto& q = an ("Sub Cathedral", { { wSaw, -12, 4, 0.8f, true, 0.0f, 1 }, { wSaw, 0, 3, 0.6f, true, 0.0f, 1 }, { wSaw, 7, 4, 0.45f, true, 0.0f, 1 }, { wSaw, 12, 5, 0.35f, true, 0.0f, 1 } }, 1300, 0.1f, 0.8f, 1.6f, 5.0f); q.fenv = 0.0f; q.frise = 1.0f; q.fdec = 1.0f; q.fsus = 1.0f; q.phas = 1.0f; q.phasHz = 0.07f; q.weight = 2.0f; q.mvHz = 0.03f; q.mvOct = 0.5f; q.gain = 0.2287f; }
        // les memes familles, poussees
        { auto& q = an ("Burnt Pad", { { wSqr, 0, 9, 0.9f, true, 0.4f, 1 }, { wTri, 12, 12, 0.8f, true, 0.0f, 1 } }, 1400, 0.1f, 2.2f, 0.35f, 1.7f); q.fenv = 0.6f; q.frise = 0.6f; q.fdec = 2.5f; q.fsus = 0.6f; q.flt = 1; q.sat = 1.5f; q.bus = 1.2f; q.weight = 1.0f; q.tone = 2800.0f; q.hiss = 0.35f; q.vib = 0.20f; q.vibHz = 0.7f; q.drop = -0.7f; q.dropT = 0.35f; q.gain = 0.1167f; }
        { auto& q = an ("Molten Titan", { { wSaw, 0, 19, 1.0f, true, 0.0f, 3 }, { wSaw, -12, 9, 1.0f, true, 0.0f, 1 } }, 260, 0.7f, 2.4f, 0.25f, 2.6f); q.fenv = 3.6f; q.frise = 2.8f; q.fdec = 4.0f; q.fsus = 0.35f; q.flt = 2; q.sat = 1.8f; q.bus = 1.4f; q.weight = 3.0f; q.tone = 9000.0f; q.mvHz = 0.21f; q.mvOct = 1.1f; q.gain = 0.0933f; }
        { auto& q = an ("Rust Strings", { { wSaw, 0, 23, 0.9f, true, 0.0f, 3 }, { wSaw, 12, 16, 0.7f, true, 0.0f, 2 } }, 380, 0.0f, 1.6f, 0.3f, 1.2f); q.fenv = 0.0f; q.frise = 0.5f; q.fdec = 1.0f; q.fsus = 1.0f; q.flt = 3; q.sat = 2.0f; q.bus = 1.5f; q.ens = 1.0f; q.hiss = 0.12f; q.pres = 4.0f; q.tone = 8500.0f; q.vib = 0.22f; q.vibHz = 4.6f; q.mvOct = 0.1f; q.gain = 0.1406f; }
        { auto& q = an ("Furnace", { { wSaw, 0, 9, 0.9f, true, 0.0f, 2 }, { wSqr, -12, 5, 0.9f, true, 0.0f, 1 } }, 300, 0.55f, 3.0f, 0.001f, 0.5f); q.fenv = 4.6f; q.frise = 0.0f; q.fdec = 0.32f; q.fsus = 0.1f; q.sat = 2.4f; q.bus = 1.8f; q.ring = 0.45f; q.ringR = 1.5f; q.weight = 4.0f; q.pres = 4.0f; q.tone = 9000.0f; q.d = 1.1f; q.s = 0.35f; q.velCut = 1.0f; q.mvOct = 0.05f; q.gain = 0.1359f; }
        { auto& q = an ("Torn Velvet", { { wTri, 0, 4, 1.0f, true, 0.0f, 1 }, { wSqr, -12, 6, 0.7f, true, 0.5f, 1 }, { wSaw, 0, 14, 0.6f, true, 0.0f, 1 } }, 700, 0.55f, 1.8f, 0.5f, 2.2f); q.fenv = 0.0f; q.frise = 1.0f; q.fdec = 1.0f; q.fsus = 1.0f; q.sat = 1.5f; q.bus = 1.0f; q.ens = 0.5f; q.shHz = 3.2f; q.shOct = 2.3f; q.weight = 3.0f; q.tone = 8000.0f; q.mvOct = 0.2f; q.gain = 0.1041f; }
        { auto& q = an ("Doom Ladder", { { wSaw, -24, 5, 1.0f, true, 0.0f, 1 }, { wSqr, -24, 0, 0.9f, false, 0.0f, 1 }, { wSaw, -12, 3, 0.6f, true, 0.0f, 1 } }, 240, 0.2f, 3.0f, 0.05f, 2.4f); q.fenv = 0.8f; q.frise = 0.3f; q.fdec = 3.5f; q.fsus = 0.5f; q.sat = 2.2f; q.bus = 2.0f; q.weight = 8.0f; q.tone = 1500.0f; q.mvHz = 0.06f; q.mvOct = 0.2f; q.gain = 0.0830f; }
        ms ("Toy Piano","KEYS",{ { bToy, 1, 0 } }, 0.0005f, 1, 1, 0.5f, 1.089f).velCut = 0.8f;
        { auto& q = ms ("Worn Upright","KEYS",{ { bWorn, 1, 0 } }, 0.001f, 1, 1, 0.4f, 1.120f); q.cut = 8500; q.velCut = 1.2f; }
        // famille saturee, suite
        { auto& q = an ("Iron Wall", { { wSaw, 0, 30, 0.8f, true, 0.0f, 4 }, { wSaw, 12, 24, 0.5f, true, 0.0f, 2 }, { wSaw, -12, 12, 0.7f, true, 0.0f, 1 } }, 6500, 0.0f, 1.6f, 0.004f, 0.7f); q.fenv = 0.0f; q.frise = 0.1f; q.fdec = 1.0f; q.fsus = 1.0f; q.sat = 1.4f; q.bus = 2.0f; q.weight = 4.0f; q.pres = 5.0f; q.tone = 12500.0f; q.mvOct = 0.1f; q.gain = 0.0998f; }
        { auto& q = an ("Reese Choir", { { wSaw, -12, 42, 1.0f, true, 0.0f, 1 }, { wSaw, 0, 38, 0.6f, true, 0.0f, 1 } }, 1100, 0.12f, 2.2f, 0.12f, 1.2f); q.fenv = 0.0f; q.frise = 0.4f; q.fdec = 1.0f; q.fsus = 1.0f; q.sat = 1.2f; q.bus = 1.5f; q.phas = 1.0f; q.phasHz = 0.31f; q.weight = 5.0f; q.tone = 5000.0f; q.mvHz = 0.11f; q.mvOct = 0.4f; q.gain = 0.0827f; }
        { auto& q = an ("Torn Sync", { { wSync, 0, 5, 1.0f, true, 2.2f, 1 }, { wSync, -12, 3, 0.5f, true, 0.9f, 1 } }, 900, 0.35f, 1.5f, 0.004f, 0.8f); q.fenv = 1.6f; q.frise = 0.0f; q.fdec = 2.2f; q.fsus = 0.1f; q.d = 1.6f; q.s = 0.3f; q.flt = 1; q.sat = 1.4f; q.bus = 1.4f; q.pres = 3.0f; q.tone = 11000.0f; q.mvOct = 0.9f; q.mvHz = 0.23f; q.gain = 0.1690f; }
        { auto& q = an ("Acid Cathedral", { { wSaw, 0, 4, 1.0f, true, 0.0f, 1 } }, 330, 0.93f, 1.5f, 0.15f, 2.6f); q.fenv = 1.2f; q.frise = 1.2f; q.fdec = 3.5f; q.fsus = 0.5f; q.sat = 2.0f; q.bus = 0.9f; q.weight = 2.0f; q.tone = 9000.0f; q.mvHz = 0.34f; q.mvOct = 1.7f; q.gain = 0.1282f; }
        { auto& q = an ("Growler", { { wSaw, -12, 12, 1.0f, true, 0.0f, 2 }, { wSqr, 0, 6, 0.5f, true, 0.4f, 1 } }, 2600, 0.1f, 2.4f, 0.03f, 0.9f); q.fenv = 0.0f; q.frise = 0.3f; q.fdec = 1.0f; q.fsus = 1.0f; q.sat = 2.0f; q.bus = 1.8f; q.grow = 0.6f; q.vow = 0.95f; q.vowA = 1; q.vowB = 0; q.vowHz = 1.9f; q.weight = 3.0f; q.tone = 7000.0f; q.mvOct = 0.1f; q.gain = 0.1446f; }
        { auto& q = an ("Magma Brass", { { wSaw, 0, 7, 1.0f, true, 0.0f, 1 }, { wSaw, 0, 0, 0.8f, false, 0.0f, 1 }, { wSaw, -12, 4, 0.5f, true, 0.0f, 1 } }, 330, 0.16f, 1.9f, 0.1f, 0.6f); q.fenv = 3.4f; q.frise = 0.2f; q.fdec = 1.1f; q.fsus = 0.62f; q.sat = 1.4f; q.bus = 1.1f; q.pres = 4.0f; q.tone = 9000.0f; q.vib = 0.14f; q.vibHz = 5.4f; q.drop = -2.0f; q.dropT = 0.07f; q.velCut = 1.2f; q.mvOct = 0.1f; q.gain = 0.1101f; }
        { auto& q = an ("Fuzz Monks", { { wSqr, 0, 2, 0.9f, true, 0.0f, 1 }, { wSqr, 7, 3, 0.7f, true, 0.0f, 1 }, { wSqr, -12, 2, 0.9f, true, 0.0f, 1 } }, 1900, 0.0f, 3.4f, 0.25f, 1.8f); q.fenv = 0.0f; q.frise = 0.8f; q.fdec = 1.0f; q.fsus = 1.0f; q.sat = 4.5f; q.bus = 2.6f; q.vow = 0.75f; q.vowA = 3; q.vowB = 3; q.vowHz = 0.1f; q.weight = 1.0f; q.tone = 2800.0f; q.mvOct = 0.1f; q.gain = 0.1890f; }
        { auto& q = an ("Sludge", { { wSaw, -12, 18, 1.0f, true, 0.0f, 2 }, { wSqr, -24, 7, 1.0f, true, 0.0f, 1 } }, 900, 0.15f, 3.4f, 0.006f, 1.1f); q.fenv = 1.0f; q.frise = 0.02f; q.fdec = 1.2f; q.fsus = 0.4f; q.sat = 3.0f; q.bus = 2.4f; q.ring = 0.6f; q.ringR = 0.749f; q.crush = 0.8f; q.drop = 5.0f; q.dropT = 0.09f; q.weight = 5.0f; q.tone = 5500.0f; q.mvOct = 0.2f; q.gain = 0.1018f; }
        { auto& q = an ("Overheat", { { wSqr, 0, 11, 1.0f, true, 1.1f, 2 }, { wSaw, 12, 10, 0.35f, true, 0.0f, 1 } }, 1700, 0.4f, 2.2f, 0.05f, 1.2f); q.fenv = 0.4f; q.frise = 0.4f; q.fdec = 2.0f; q.fsus = 0.6f; q.sat = 1.8f; q.bus = 1.4f; q.chopHz = 5.6f; q.chop = 0.92f; q.ens = 0.4f; q.pres = 3.0f; q.weight = 2.0f; q.tone = 9500.0f; q.mvHz = 0.13f; q.mvOct = 0.7f; q.gain = 0.1779f; }
        { auto& q = an ("Black Sun", { { wSaw, 0, 28, 0.8f, true, 0.0f, 3 }, { wSaw, -12, 14, 0.8f, true, 0.0f, 1 } }, 130, 0.45f, 2.0f, 2.2f, 6.0f); q.fenv = 4.8f; q.frise = 8.0f; q.fdec = 9.0f; q.fsus = 0.85f; q.flt = 2; q.hiss = 0.9f; q.sat = 1.5f; q.bus = 1.6f; q.phas = 0.5f; q.phasHz = 0.05f; q.weight = 4.0f; q.tone = 9000.0f; q.mvHz = 0.04f; q.mvOct = 0.6f; q.gain = 0.0998f; }
        // pianos jouets : tiges frappees, caisse et mecanique modelisees
        { auto& q = ms ("Broken Toy","KEYS",{ { bToyOld, 1, 0 } }, 0.0005f, 1, 1, 0.6f, 0.883f); q.velCut = 0.6f; q.weight = 3; q.bus = 0.40f; }
        { auto& q = ms ("Music Box","KEYS",{ { bBox, 1, 0 } }, 0.0005f, 1, 1, 1.2f, 1.205f); q.velCut = 0.6f; }
        { auto& q = ms ("Crushed Toy","KEYS",{ { bToy, 1, 0 }, { bToyOld, 0.7f, -12 } }, 0.0005f, 1, 1, 0.7f, 0.724f); q.velCut = 0.5f; q.bus = 2.13f; q.weight = 6; q.pres = 3; q.tone = 5500; }
        { auto& q = ms ("Haunted Toy","KEYS",{ { bToyOld, 1, 0 }, { bBox, 0.35f, 12, 9 }, { bOoh, 0.35f, -12, 0, 1.2f } }, 0.0005f, 1, 1, 1.6f, 0.885f); q.velCut = 0.5f; q.vib = 0.22f; q.vibHz = 0.9f; q.ens = 0.3f; q.weight = 3; q.bus = 0.60f; q.tone = 7000; }
        return v;
    }();
    return p;
}
inline const int numFactorySounds = (int) patches().size();
constexpr int sampleSound = 999;                                            // sample enregistre (28 dans les projets de la 1.0)

struct Sample { std::vector<float> data; double rate = 48000; float root = 60.0f; };

// reglages communs a toutes les voix d'un synthe
struct SynthCtl { float bend = 0, vibDepth = 0, vibHz = 5.5f, glide = 0, atk = -1, dec = -1, sus = -1, rel = -1, bpm = 120; bool stereo = true; const Sample* smp = nullptr; BankStore* banks = nullptr; };

inline float blep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

} // namespace hc
#include "Analog.h"
namespace hc
{
struct Voice
{
    const Patch* p = nullptr;
    int note = -1, age = 0, group = 0; bool on = false, held = false, bass = false;
    float vel = 1, pitch = 60, target = 60, env = 0, sr = 48000, t = 0, fe = 0, lfo = 0, trL = 0, pan = 0;
    int stage = 0; Eng lastEng = VA;
    float ph[10] {}, amp[10] {}, dk[10] {}, fb1 = 0;
    float ic1[2] {}, ic2[2] {}, bp[3][2] {}, dc = 0, dcx = 0;
    std::vector<float> dl; int dlN = 0, dlP = 0; float dlF = 0, ap = 0, apx = 0;
    double sp = 0; const Zone* zn[3] {}; double zp[3] {}; float zg[3] {}, rise = 0; bool pending = false;
    AnalogVoice ana;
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
        if (pa.eng == LAD) ana.start (soft && lastEng == LAD, rng);
        lastEng = pa.eng;
        if (pa.eng == MS)
        {
            rise = pa.frise > 0 ? 0.0f : 1.0f; trL = 0; pending = true; resolve (c);
        }
    }
    // couches trouvees dans les banques ; si elles se chargent encore, la note attend et part des qu'elles sont pretes
    void resolve (const SynthCtl& c)
    {
        if (c.banks == nullptr) { kill(); return; }
        for (auto& y : p->lay) if (y.bank >= 0 && c.banks->get (y.bank) == nullptr) { c.banks->want (y.bank); return; }
        pending = false;
        for (int i = 0; i < 3; ++i)
        {
            const auto& y = p->lay[i]; zn[i] = y.bank >= 0 ? c.banks->get (y.bank)->find ((float) note + y.st, vel) : nullptr; zp[i] = 0; zg[i] = y.in > 0 ? 0.0f : 1.0f;
            if (zn[i] != nullptr && y.bank >= numSampled) zp[i] = (double) ((0.5f + 0.5f * rng()) * (float) (zn[i]->n - 8));      // nappes : jamais deux fois le meme depart
        }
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
        if (q.eng == LAD) { renderAnalog (L, R, n, c, pn, ka, kd, S, kr, gL, gR); return; }
        if (q.eng == MS) { renderBanks (L, R, n, c, pn, ka, kd, S, kr, kf, gL, gR); return; }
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

    void renderAnalog (float* L, float* R, int n, const SynthCtl& c, float pn, float ka, float kd, float S, float kr, float gL, float gR)
    {
        const auto& q = *p; float bl[32], br[32]; const float dtS = (float) n / sr;
        // enveloppe de filtre : montee, chute vers le maintien (blocs de 0,7 ms, coupure interpolee dans le filtre)
        if (age == 0) { fe = q.frise > 0 ? 0.0f : 1.0f; rise = q.frise > 0 ? 0.0f : 1.0f; }
        if (rise < 1.0f) { rise = juce::jmin (1.0f, rise + dtS / q.frise); fe = rise * rise * (3.0f - 2.0f * rise); } else fe += (q.fsus - fe) * (1.0f - std::exp (-dtS / q.fdec * 1.6f));
        const float oct = q.track * (pn - 60.0f) / 12.0f + q.fenv * fe * (0.6f + 0.4f * vel) + q.velCut * (vel - 0.75f) * 2.0f + q.mvOct * fastSin (t * q.mvHz + (float) note * 0.21f) + ana.tol * 0.06f + (q.shHz > 0 ? q.shOct * ana.hold (t * q.shHz) : 0.0f);
        if (q.drop != 0) pn += q.drop * std::exp (-t / q.dropT);
        ana.render (bl, br, n, q, pn, juce::jlimit (50.0f, 16000.0f, q.cut * std::exp2 (oct)), sr, t, fe, c.stereo && ! bass, rng);
        float out = q.gain * (0.35f + 0.65f * vel) * (bass ? 1.25f : 1.0f); if (q.chop > 0 && ! bass) { const float c0 = 0.5f + 0.5f * softTanh (3.5f * fastSin (t * q.chopHz + 0.1f)); ana.chp += 0.45f * (1.0f - q.chop + q.chop * c0 - ana.chp); } else ana.chp = 1.0f; const float ch0 = ana.chO, dch = (ana.chp - ch0) / (float) n; ana.chO = ana.chp;
        for (int i = 0; i < n; ++i)
        {
            if (stage == 0) { env += ka; if (env >= 1.0f) { env = 1.0f; stage = 1; } }
            else if (stage == 1) env += (S - env) * kd;
            else { env -= env * kr; if (env < 0.0004f) { kill(); return; } }
            const float a = stage == 0 && q.a > 0.05f ? env * env * (3.0f - 2.0f * env) : env, e = a * out * (ch0 + dch * (float) i); L[i] += bl[i] * e * gL; R[i] += br[i] * e * gR;
        }
        t += dtS; ++age;
    }

    void renderBanks (float* L, float* R, int n, const SynthCtl& c, float pn, float ka, float kd, float S, float kr, float kf, float gL, float gR)
    {
        if (pending) { resolve (c); if (pending) { if (! held) kill(); return; } if (! on) return; }
        const auto& q = *p; float bl[32] {}, br[32] {}; const float dtS = (float) n / sr, t1 = t + dtS;
        if (rise < 1.0f) rise = juce::jmin (1.0f, rise + dtS / q.frise);
        bool alive = false;
        for (int i = 0; i < 3; ++i)
        {
            const Zone* z = zn[i]; if (z == nullptr) continue; const auto& y = q.lay[i];
            const double inc = std::exp2 ((pn + y.st + y.cents * 0.01f - z->root) / 12.0f) * z->rate / sr;
            float tg = y.in > 0 ? juce::jmin (1.0f, t1 / y.in) : 1.0f; tg *= tg * (3.0f - 2.0f * tg); if (y.hz > 0) tg *= 1.0f - y.dep * (0.5f + 0.5f * fastSin (t1 * y.hz + y.ph + (float) note * 0.137f));
            float g0 = zg[i] * y.gain * z->gain; const float g1 = tg * y.gain * z->gain, dg = (g1 - g0) / (float) n; zg[i] = tg;
            const auto* d = z->d.data(); double ps = zp[i]; const double len = z->b > 0 ? (double) (z->b - z->a) : 0;
            for (int j = 0; j < n; ++j)
            {
                if (z->b > 0) { while (ps >= z->b) ps -= len; } else if (ps >= z->n - 3) { zn[i] = nullptr; break; }
                const int ip = (int) ps; const float f = (float) (ps - ip); const auto* s0 = d + (size_t) (ip > 0 ? ip - 1 : z->b > 0 && z->a == 0 ? z->b - 1 : 0) * 2; const auto* s = d + (size_t) ip * 2; g0 += dg;
                for (int ch = 0; ch < 2; ++ch)      // interpolation cubique (Hermite)
                { const float xm = s0[ch], x0 = s[ch], x1 = s[2 + ch], x2 = s[4 + ch], c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1); (ch ? br : bl)[j] += (((c3 * f + c2) * f + c1) * f + x0) * g0; }
                ps += inc;
            }
            zp[i] = ps; alive |= zn[i] != nullptr;
        }
        const float oct = q.track * (pn - 60.0f) / 12.0f + q.fenv * fe * (0.55f + 0.45f * vel) * rise - q.fenv * (1.0f - rise) * 0.3f + q.velCut * (vel - 0.75f) * 2.0f + (q.mvHz > 0 ? q.mvOct * fastSin (t * q.mvHz + (float) note * 0.21f) : 0.0f);
        const float cut = juce::jlimit (60.0f, sr * 0.45f, q.cut * std::exp2 (oct)); const bool filt = cut < 15000.0f; const float g = std::tan (3.14159f * cut / sr), k = 2.0f - 1.9f * q.res, a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float out = q.gain * (0.35f + 0.65f * vel) * (bass ? 1.25f : 1.0f);
        for (int i = 0; i < n; ++i)
        {
            if (stage == 0) { env += ka; if (env >= 1.0f) { env = 1.0f; stage = 1; } }
            else if (stage == 1) env += (S - env) * kd;
            else { env -= env * kr; if (env < 0.0004f) { kill(); return; } }
            if (q.frise <= 0 || rise >= 1.0f) fe -= fe * kf;
            float l = bl[i], r = br[i]; if (! c.stereo || bass) l = r = 0.5f * (l + r);
            if (filt) for (int ch = 0; ch < 2; ++ch)
            { float& x = ch ? r : l; const float v3 = x - ic2[ch], v1 = a1 * ic1[ch] + a2 * v3, v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3; ic1[ch] = 2.0f * v1 - ic1[ch]; ic2[ch] = 2.0f * v2 - ic2[ch]; x = v2; }
            float tl = 1, tr = 1; if (q.trem > 0) { trL += q.tremHz / sr; if (trL > 1) trL -= 1; const float w = fastSin (trL); tl = 1.0f - q.trem * (0.5f + 0.5f * w); tr = q.autoPan && c.stereo && ! bass ? 1.0f - q.trem * (0.5f - 0.5f * w) : tl; }
            const float a = stage == 0 && q.a > 0.05f ? env * env * (3.0f - 2.0f * env) : env, e = a * out; L[i] += l * e * gL * tl; R[i] += r * e * gR * tr;
        }
        t = t1; ++age; if (! alive) kill();
    }
};

class Synth
{
public:
    static constexpr int numVoices = 18;
    SynthCtl ctl;
    void prepare (float sr) { srate = sr; thick.clear(); for (auto& v : voices) v.prepare (sr); last = -1; }
    void setPatch (int s)
    {
        static const Patch smp = [] { Patch q { "Sample","USER",SMP }; q.a = 0.002f; q.d = 1; q.s = 1; q.r = 0.12f; q.gain = 1; return q; }();
        patch = s >= sampleSound ? &smp : &patches()[(size_t) juce::jlimit (0, numFactorySounds - 1, s)];
        if (patch->eng == MS && ctl.banks != nullptr) for (auto& y : patch->lay) if (y.bank >= 0) ctl.banks->want (y.bank);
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
        if (patch->bus > 0 || patch->ens > 0 || patch->weight > 0 || patch->phas > 0 || patch->vow > 0)          // l'accord entier : ensemble, saturation, poids
        { float tl[32] {}, tr[32] {}; renderVoices (tl, tr, bL, bR, n, gA, gB); thick.process (tl, tr, n, *patch, srate); for (int i = 0; i < n; ++i) { L[i] += tl[i]; R[i] += tr[i]; } return; }
        renderVoices (L, R, bL, bR, n, gA, gB);
    }
    float srate = 48000; Thick thick;
    void renderVoices (float* L, float* R, float* bL, float* bR, int n, float gA, float gB)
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
