#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <BinaryData.h>
#include <cmath>
#include <functional>
#include <vector>

//==============================================================================
// Hitchord : banques de sons, partagees entre toutes les instances et chargees en arriere-plan.
//  - echantillons libres (CC0) en OGG ;
//  - nappes calculees (synthese spectrale a bandes larges, boucles parfaites de 3 a 6 s, stereo reelle) ;
//  - gels : spectre d'un vrai instrument fige et rendu infini.
//==============================================================================
namespace hc
{
struct Zone { float root = 60, rate = 44100, gain = 1; int n = 0, a = 0, b = 0, lo = 0, hi = 127, vel = 0; std::vector<juce::int16> d; };   // d : gauche / droite entrelaces
struct Bank
{
    std::vector<Zone> z;
    const Zone* find (float note, float vel) const
    {
        const int q = juce::jlimit (0, 127, (int) std::lround (note)); const Zone* r = nullptr;
        for (auto& x : z) if (q >= x.lo && q <= x.hi) { if (r == nullptr || (vel > 0.72f ? x.vel > r->vel : x.vel < r->vel)) r = &x; } return r;
    }
};

enum BankId { bGrand, bFelt, bRhodes, bTx, bChime, bGlass, bBow, bOrgan, bStr, bToy, bWorn, bToyOld, bBox, numSampled,
              bWarm = numSampled, bSilk, bHollow, bAah, bOoh, bPipes, bMetal, bAir, bDeep, bEns, bFifth, bCrystal,
              bFzGrand, bFzFelt, bFzRhodes, bFzGlass, bFzStr, bFzBow, numBanks };

class BankStore : private juce::Thread
{
public:
    BankStore() : Thread ("Hitchord banks") { startThread (juce::Thread::Priority::low); }
    ~BankStore() override { stopThread (8000); for (auto& b : ready) delete b.load(); }
    const Bank* get (int id) const { return ready[id].load (std::memory_order_acquire); }
    void want (int id) { if (! asked[id].load (std::memory_order_relaxed)) asked[id].store (true, std::memory_order_relaxed); }   // sans verrou : appelable par le thread audio
    void loadNow (int id) { if (get (id) != nullptr) return; const juce::ScopedLock l (lock); if (get (id) == nullptr) ready[id].store (build (id), std::memory_order_release); }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            for (int i = 0; i < numBanks && ! threadShouldExit(); ++i) if (asked[i].load (std::memory_order_relaxed) && get (i) == nullptr) loadNow (i);
            wait (15);
        }
    }

    Bank* build (int id) { return id < numSampled ? sampled (id) : id < bFzGrand ? pad (id) : freeze (id); }

    static Bank* sampled (int id)
    {
        static const char* const names[numSampled] = { "grand","felt","rhodes","txep","chime","glass","bowvib","organ","str","toy","worn","toyold","mbox" };
        auto* bk = new Bank; juce::OggVorbisAudioFormat fmt;
        for (auto& line : juce::StringArray::fromLines (juce::String::fromUTF8 (BinaryData::samples_txt, BinaryData::samples_txtSize)))
        {
            const auto t = juce::StringArray::fromTokens (line, " ", ""); if (t.size() < 9 || t[0] != names[id]) continue;
            int sz = 0; const auto* data = BinaryData::getNamedResource (t[1].replaceCharacter ('.', '_').toRawUTF8(), sz); if (data == nullptr) { jassertfalse; continue; }
            std::unique_ptr<juce::AudioFormatReader> r (fmt.createReaderFor (new juce::MemoryInputStream (data, (size_t) sz, false), true)); if (r == nullptr) { jassertfalse; continue; }
            Zone z; z.n = (int) r->lengthInSamples; z.rate = (float) r->sampleRate; z.root = t[2].getFloatValue(); z.lo = t[3].getIntValue(); z.hi = t[4].getIntValue(); z.vel = t[5].getIntValue(); z.a = t[6].getIntValue(); z.b = t[7].getIntValue(); z.gain = t[8].getFloatValue();
            juce::AudioBuffer<float> b (2, z.n); r->read (&b, 0, z.n, 0, true, true); pack (z, b.getReadPointer (0), b.getReadPointer (1)); bk->z.push_back (std::move (z));
        }
        return bk;
    }
    static void pack (Zone& z, const float* l, const float* r)
    {
        float pk = 1e-6f; for (int i = 0; i < z.n; ++i) pk = juce::jmax (pk, std::abs (l[i]), std::abs (r[i]));
        const float k = 32000.0f / pk; z.gain *= pk / 32000.0f; z.d.resize ((size_t) (z.n + 4) * 2);
        for (int i = 0; i < z.n + 4; ++i) { const int j = i < z.n ? i : z.b > 0 ? juce::jmin (z.n - 1, z.a + i - z.b) : z.n - 1; z.d[(size_t) i * 2] = (juce::int16) std::lrint (l[j] * k); z.d[(size_t) i * 2 + 1] = (juce::int16) std::lrint (r[j] * k); }
    }

    // amplitude par bin -> deux canaux a phases aleatoires : boucle parfaite, aucun raccord
    static Zone spectral (const std::vector<float>& mag, int order, float root, float width, juce::uint32 seed)
    {
        const int N = 1 << order; juce::dsp::FFT fft (order); Zone z; z.root = root; z.n = N; z.a = 0; z.b = N; std::vector<float> ch[2]; juce::uint32 s = seed * 2654435761u + 77u;
        auto rnd = [&s] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) s * 2.3283064e-10f; };
        for (auto& c : ch) c.assign ((size_t) N * 2, 0.0f);
        for (int k = 1; k < N / 2; ++k) { const float m = mag[(size_t) k], p = rnd() * 6.2831853f, q = p + (rnd() - 0.5f) * 6.2831853f * width; if (m <= 0) continue; ch[0][(size_t) k * 2] = m * std::cos (p); ch[0][(size_t) k * 2 + 1] = m * std::sin (p); ch[1][(size_t) k * 2] = m * std::cos (q); ch[1][(size_t) k * 2 + 1] = m * std::sin (q); }
        double e = 0; for (auto& c : ch) { fft.performRealOnlyInverseTransform (c.data()); for (int i = 0; i < N; ++i) e += (double) c[(size_t) i] * c[(size_t) i]; }
        z.gain = 0.12f / (float) std::sqrt (e / (2.0 * N) + 1e-30); pack (z, ch[0].data(), ch[1].data()); return z;
    }

    static float formant (float f, const float (&c)[4], const float (&g)[4], float w) { float s = 0.012f; for (int i = 0; i < 4; ++i) { const float d = (f - c[i]) / (w + c[i] * 0.05f); s += g[i] / (1.0f + d * d); } return s; }

    static Bank* pad (int id)
    {
        struct Def { float bw, bwScale, width; int maxH; std::function<float (int, float)> amp, ratio; };
        auto harm = [] (int n, float) { return (float) n; };
        Def d { 25, 1, 0.9f, 400, [] (int n, float) { return 1.0f / (float) n; }, harm };
        switch (id)
        {
            case bWarm:    d = { 26, 1.0f, 0.9f, 400, [] (int n, float) { return std::pow ((float) n, -1.25f) * (n & 1 ? 1.0f : 0.8f); }, harm }; break;
            case bSilk:    d = { 13, 1.0f, 0.8f, 600, [] (int n, float) { return 1.0f / (float) n; }, harm }; break;
            case bHollow:  d = { 16, 0.9f, 0.9f, 300, [] (int n, float) { return (n & 1 ? 1.0f : 0.10f) * std::pow ((float) n, -1.35f); }, harm }; break;
            case bAah:     d = { 30, 0.75f, 1.0f, 400, [] (int n, float f) { return std::pow ((float) n, -0.75f) * formant (f, { 720, 1120, 2600, 3400 }, { 1, 0.6f, 0.22f, 0.14f }, 60); }, harm }; break;
            case bOoh:     d = { 28, 0.75f, 1.0f, 300, [] (int n, float f) { return std::pow ((float) n, -0.8f) * formant (f, { 340, 820, 2300, 3100 }, { 1, 0.35f, 0.05f, 0.03f }, 55); }, harm }; break;
            case bPipes:   d = { 9, 0.6f, 0.8f, 9, [] (int n, float) { static const float a[10] = { 0, 0.7f, 1, 0.55f, 0.7f, 0.3f, 0.42f, 0.2f, 0.16f, 0.1f }; return a[juce::jmin (9, n)]; }, [] (int n, float) { static const float r[10] = { 0, 0.5f, 1, 1.5f, 2, 3, 4, 6, 8, 12 }; return r[juce::jmin (9, n)]; } }; break;
            case bMetal:   d = { 7, 0.35f, 1.0f, 11, [] (int n, float) { static const float a[12] = { 0, 0.55f, 1, 0.5f, 0.62f, 0.34f, 0.4f, 0.25f, 0.2f, 0.15f, 0.1f, 0.08f }; return a[juce::jmin (11, n)]; }, [] (int n, float) { static const float r[12] = { 0, 0.5f, 1, 2, 3, 4.01f, 5.43f, 6.79f, 8.21f, 10.1f, 12.6f, 15.3f }; return r[juce::jmin (11, n)]; } }; break;
            case bAir:     d = { 95, 0.9f, 1.0f, 120, [] (int n, float f) { return std::pow ((float) n, -0.9f) * (0.3f + std::exp (-f / 3800.0f)); }, harm }; break;
            case bDeep:    d = { 30, 0.8f, 0.6f, 60, [] (int n, float) { return std::pow ((float) n, -2.1f); }, [] (int n, float) { return (float) n * 0.5f; } }; break;
            case bEns:     d = { 34, 0.85f, 1.0f, 500, [] (int n, float f) { return std::pow ((float) n, -1.0f) * (0.45f + formant (f, { 300, 950, 2700, 4600 }, { 0.9f, 0.6f, 0.5f, 0.25f }, 260)); }, harm }; break;
            case bFifth:   d = { 20, 0.9f, 0.9f, 240, [] (int n, float) { return std::pow ((float) n, -1.15f) * (n % 3 == 0 ? 0.75f : n % 2 == 0 ? 1.0f : 0.0f); }, [] (int n, float) { return (float) n * 0.5f; } }; break;
            case bCrystal: d = { 5, 0.5f, 1.0f, 8, [] (int n, float) { static const float a[9] = { 0, 1, 0.5f, 0.12f, 0.45f, 0.06f, 0.22f, 0.28f, 0.12f }; return a[juce::jmin (8, n)]; }, [] (int n, float) { static const float r[9] = { 0, 1, 2, 3, 4, 5, 6, 8, 12 }; return r[juce::jmin (8, n)]; } }; break;
            default: break;
        }
        auto* bk = new Bank; const int step = id == bAah || id == bOoh ? 5 : 8; const int first = 28, count = step == 5 ? 15 : 10;
        for (int q = 0; q < count; ++q)
        {
            const float root = (float) (first + q * step), f0 = 440.0f * std::exp2 ((root - 69.0f) / 12.0f), sr = 44100; const int order = root < 66 ? 18 : 17, N = 1 << order; const float bin = sr / (float) N;
            std::vector<float> mag ((size_t) N / 2 + 1, 0.0f);
            for (int n = 1; n <= d.maxH; ++n)
            {
                const float r = d.ratio (n, f0), f = f0 * r; if (f > 17500.0f) break; const float a = d.amp (n, f) ; if (a < 1e-5f) continue;
                const float w = juce::jmax (0.18f, (std::exp2 (d.bw / 1200.0f) - 1.0f) * f0 * std::pow (r, d.bwScale)) / bin, c = f / bin, norm = a / std::sqrt (w); const int lo = juce::jmax (1, (int) (c - 3.2f * w)), hi = juce::jmin (N / 2 - 1, (int) (c + 3.2f * w) + 1);
                for (int k = lo; k <= hi; ++k) { const float x = ((float) k - c) / w; mag[(size_t) k] += norm * std::exp (-x * x); }
            }
            auto z = spectral (mag, order, root, d.width, (juce::uint32) (id * 100 + q + 1)); z.lo = q == 0 ? 0 : (int) root - (step - 1) / 2; z.hi = q == count - 1 ? 127 : (int) root + step / 2; bk->z.push_back (std::move (z));
        }
        return bk;
    }

    Bank* freeze (int id)
    {
        static const int src[] = { bGrand, bFelt, bRhodes, bGlass, bStr, bBow }; const int from = src[id - bFzGrand]; loadNow (from); const auto* in = get (from); auto* bk = new Bank; if (in == nullptr) return bk;
        for (auto& s : in->z)
        {
            if (s.vel != 0) continue; const int order = 17, N = 1 << order; const int st = juce::jmin (s.n / 4, (int) (s.rate * (s.b > 0 ? 0.9f : 0.12f))), len = juce::jmin (N, s.n - st); if (len < 4096) continue;
            juce::dsp::FFT fft (order); std::vector<float> sum ((size_t) N / 2 + 1, 0.0f);
            for (int c = 0; c < 2; ++c)
            {
                std::vector<float> x ((size_t) N * 2, 0.0f); for (int i = 0; i < len; ++i) x[(size_t) i] = (float) s.d[(size_t) (st + i) * 2 + (size_t) c] * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) len));
                fft.performRealOnlyForwardTransform (x.data(), true); for (int k = 1; k < N / 2; ++k) sum[(size_t) k] += x[(size_t) k * 2] * x[(size_t) k * 2] + x[(size_t) k * 2 + 1] * x[(size_t) k * 2 + 1];
            }
            // bruit de fond retire, raies legerement elargies (battement doux)
            const float f0 = 440.0f * std::exp2 ((s.root - 69.0f) / 12.0f), bin = s.rate / (float) N; float pk = 0; for (int k = 1; k < N / 2; ++k) pk = juce::jmax (pk, sum[(size_t) k]); std::vector<float> mag (sum.size(), 0.0f);
            for (int k = 2; k < N / 2 - 1; ++k)
            {
                const float f = (float) k * bin; if (f < f0 * 0.7f || f > 15000) continue; const int w = 1 + (int) (f * 0.0014f / bin); float m = 0, t = 0; for (int j = -w; j <= w; ++j) if (k + j > 0 && k + j < N / 2) { const float g = 1.0f - (float) std::abs (j) / (float) (w + 1); m += sum[(size_t) (k + j)] * g; t += g; }
                m /= t; mag[(size_t) k] = m < pk * 1e-8f ? 0.0f : std::sqrt (m);
            }
            auto z = spectral (mag, order, s.root, 1.0f, (juce::uint32) (id * 100 + (int) bk->z.size() + 1)); z.rate = s.rate; z.lo = s.lo; z.hi = s.hi; bk->z.push_back (std::move (z));
        }
        return bk;
    }

    juce::CriticalSection lock; std::atomic<const Bank*> ready[numBanks] {}; std::atomic<bool> asked[numBanks] {};
};
} // namespace hc
