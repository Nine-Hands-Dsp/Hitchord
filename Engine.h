#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "Theory.h"
#include "Synth.h"
#include "Drums.h"
#include "Fx.h"

//==============================================================================
// Hitchord : jeu (11 modes), looper de notes 6 pistes, sequenceur, capture, MIDI.
// Tout tourne par pas de 32 echantillons. L'interface n'echange que des atomiques et une file sans verrou.
//==============================================================================
namespace hc
{
enum Mode { mPlay, mStrum, mLead, mDrone, mArp, mRepeat, mSeq, mDrums, mBeats, mSample, mMixer, mVocoder, numModes };
inline const char* const modeNames[numModes] = { "Play","Strum","Lead","Drone","Arp","Repeat","Seq","Drums","Beats","Sample","Mixer","Vocoder" };
enum Part : uint8_t { pChord, pBass, pLead, pDrum, numParts };
inline const char* const arpNames[]   = { "Up","Down","Up/Down","Down/Up","Random","Finger" };
inline const char* const rate2Names[] = { "1/1","1/2","1/4","1/8","1/16","1/16T","1/32" };
inline float rate2Beats (int r) { static const float b[7] = { 4, 2, 1, 0.5f, 0.25f, 1.0f / 6.0f, 0.125f }; return b[juce::jlimit (0, 6, r)]; }
inline const char* const quantNames[] = { "Off","1/16","1/8","1/4","1/2","1 Bar" };
inline float quantBeats (int q) { static const float b[6] = { 0, 0.25f, 0.5f, 1, 2, 4 }; return b[juce::jlimit (0, 5, q)]; }
inline const char* const envNames[]   = { "Sound","Long","Short","Swell","Pluck","Touch","Sustain","Keys" };
struct EnvDef { float a, d, s, r; };
inline EnvDef envDef (int e) { static const EnvDef t[8] = { {-1,-1,-1,-1}, {0.8f,1.0f,0.7f,2.0f}, {0.1f,0.1f,1,1}, {0.8f,0.3f,0.8f,2}, {0.005f,0.08f,0,0.18f}, {0.025f,0.26f,0.66f,0.05f}, {0.2f,0.3f,0.85f,3}, {0.005f,1.2f,0.55f,0.7f} }; return t[juce::jlimit (0, 7, e)]; }

struct Cfg      // photo des reglages au debut du bloc
{
    float volume = 1; int sound = 0, leadSound = 0, key = 0, scale = 0, octave = 0, mode = 0, joyMode = 0, spread = 0, bass = 0, glide = 0, env = 0, voices = 0;
    bool lead = false, clearLow = false, stereo = true, follow = true, line = false, beatOn = false, metro = false;
    float attack = 0, release = 0, strum = 80, human = 0.15f, swing = 0, morph = 1, bpm = 120;
    int arpPat = 0, arpRate = 3, arpLayer = 0, repRate = 3, stepRate = 2, quant = 0, kit = 0, style = 0, var = 0, lfo = 0, loopLen = 0, kbd = 0, split = 60; bool sync = true;
    float lvl[6] = { 1,1,1,1,1,1 }, part[4] = { 1,1,1,1 }; bool mute[6] {};
    FxParams fx;
    bool voc = false; float vocForm = 0.5f, vocBreath = 0.3f, vocDry = 0;    // mode Vocoder (joue comme Play)
};

struct Ev { float t; uint8_t type, part, note, vel; };                      // type 0 = relache, 1 = note, 2 = batterie (note = son)
struct TrackData { std::vector<Ev> ev; float len = 0; int key = 0, sound = 0, kit = 0, part = pChord; };
enum TState { tEmpty, tArmed, tRec, tPlay };

enum class Cmd : uint8_t { keyDown, keyUp, joyClick, loopClick, loopClear, loopClearAll, loopSelect, loopSound, capture, transport, seqClick, seqCursor, seqClear, sampleRec, panic, tap };
struct CmdMsg { Cmd c; int a; float b; };

// cibles du MIDI Learn qui ne sont pas des parametres
enum Target { tgNone = 0, tgKey1 = 1, tgStickX = 8, tgStickY, tgStickClick, tgSustain, tgCapture, tgTransport, tgBtnKey, tgBtnSound, tgBtnMode, tgParam = 100 };

class Engine
{
public:
    // ---- interface -> audio
    void post (Cmd c, int a = 0, float b = 1)
    {
        int s1, n1, s2, n2; fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) { cmds[(size_t) s1] = { c, a, b }; fifo.finishedWrite (1); }
    }
    std::atomic<int> joy { 0 };                                             // direction tenue a l'ecran (0 = centre)
    std::atomic<int> keyOct[numKeys] {}, keyInv[numKeys] {}, keyLock[numKeys] {};
    std::atomic<uint32_t> seq[16] {}; std::atomic<int> seqLen { 8 }, seqCursor { 0 };   // pas : bit 0 actif, 1-3 touche, 4-7 direction
    std::atomic<int> learnCC[128] {}, learnNote[128] {};                    // MIDI Learn : cible par CC / note
    std::atomic<bool> learnArmed { false }; std::atomic<int> learnGot { -1 };   // recu : 0-127 CC, 128-255 note
    std::atomic<float> ccParam[128] {}; std::atomic<bool> ccParamNew[128] {};   // CC -> parametres, vides par le timer du processeur
    std::atomic<int> uiButton { 0 };                                        // bouton de facade appuye en MIDI
    std::atomic<Sample*> sampleIn { nullptr }, sampleOld { nullptr };
    std::atomic<TrackData*> trackIn[6] {}, trackOld[6] {};
    // ---- audio -> interface
    struct Disp
    {
        std::atomic<uint32_t> keys { 0 }, notes[4] {}; std::atomic<int> root { -1 }, type { 0 }, degree { 0 }, bass { -1 }, serial { 0 }, stick { 0 }, drum { 0 };
        std::atomic<int> tState[6] {}, sel { 0 }, step { -1 }, beat16 { 0 }; std::atomic<float> tLen[6] {}, tPos[6] {}, bpm { 120 }, count { 0 }, inLevel { -1.0f };
        std::atomic<uint64_t> tMap[6] {}; std::atomic<bool> run { false }, seqRun { false }; std::atomic<int> capture { 0 }, recFull { 0 };
    } disp;
    std::atomic<bool> pubReady[6] {}; TrackData pub[6];                     // copie des pistes pour l'etat du projet et l'export MIDI
    std::atomic<int> sampleState { 0 }; std::vector<float> sampleBuf; std::atomic<int> sampleN { 0 };   // 1 = enregistre, 2 = a traiter
    std::atomic<uint32_t> blocks { 0 };
    static constexpr int ringSize = 4096; struct REv { double m; Ev e; }; std::array<REv, ringSize> ring {}; std::atomic<uint32_t> ringN { 0 }; std::atomic<double> monoNow { 0 };

    double sampleRate = 48000;
    void prepare (double s)
    {
        sampleRate = s; sr = (float) s; chord.prepare (sr); leadS.prepare (sr); for (auto& t : trk) { t.syn.prepare (sr); t.d.ev.reserve (4096); t.dirty = t.st == tPlay; }
        drums.prepare (sr); fxA.prepare (sr); fxB.prepare (sr); vocoder.prepare (sr); sampleBuf.assign ((size_t) (s * 4.0), 0.0f);
        for (auto& p : pub) p.ev.reserve (4096);
        volS = 0; nextStep = 0; heldN = 0; live = {}; pend.fill ({});
    }

    // out[0] = principale, out[1..4] = accords, basse, melodie, batterie (nullptr = melangee a la principale)
    void process (float* const (*out)[2], int n, const float* side, const juce::MidiBuffer& in, juce::MidiBuffer& mo, const Cfg& c, bool hostPlaying, double ppq)
    {
        cfg = c; midiOut = &mo; blocks.fetch_add (1, std::memory_order_relaxed);
        swapIncoming();
        const float b0 = envDef (c.env).a;
        for (Synth* s : { &chord, &leadS })
        {
            s->ctl.banks = &banks.get();
            const auto e = envDef (c.env);
            s->ctl.atk = c.attack > 0 ? 0.0005f * std::pow (10000.0f, c.attack) : b0; s->ctl.dec = e.d; s->ctl.sus = e.s;
            s->ctl.rel = c.release > 0 ? 0.01f * std::pow (500.0f, c.release) : e.r; s->ctl.stereo = c.stereo; s->ctl.bpm = c.bpm; s->ctl.smp = smp;
            static const float gl[4] = { 0, 0.06f, 0.16f, 0.4f }; s->ctl.glide = gl[c.glide]; static const float vd[4] = { 0, 0.12f, 0.3f, 0.7f }; s->ctl.vibDepth = vd[c.lfo];
        }
        for (auto& t : trk) t.syn.ctl.banks = &banks.get();
        chord.setPatch (c.mode == mSample && smp != nullptr ? sampleSound : c.sound); leadS.setPatch (c.mode == mSample && smp != nullptr ? sampleSound : c.leadSound == 0 ? c.sound : c.leadSound - 1);
        for (auto& t : trk) { t.syn.ctl = chord.ctl; t.syn.ctl.glide = 0; t.syn.setPatch (t.d.sound); }

        if (offline) loadBanks();
        const double inc = c.bpm / 60.0 / sampleRate;
        const bool host = c.sync && hostPlaying;
        if (host && ! hostWas) { run = true; beat = ppq; resync(); }
        if (! host && hostWas) { run = false; resync(); stopSeq(); }
        hostWas = host;
        if (host && std::abs (ppq - beat) > 0.02) { beat = ppq; resync(); } else if (host) beat = ppq;
        if (c.beatOn && ! beatWas) { if (! run) { run = true; if (! host) beat = std::ceil (beat / 4) * 4; } idx16 = (int64_t) std::ceil (beat * 4 - 0.001); }
        beatWas = c.beatOn;
        if (c.mode != modeWas) { if (modeWas >= 0) leaveMode(); modeWas = c.mode; }
        if (c.key != keyWas || c.scale != scaleWas) { if (scaleWas >= 0 && c.scale != scaleWas) for (auto& k : keyLock) k = 0; keyWas = c.key; scaleWas = c.scale; retrigger(); }

        handleCmds();
        auto it = in.begin(); const auto end = in.end();
        for (int i = 0; i < n; i += 32)
        {
            const int m = juce::jmin (32, n - i); off = i;
            for (; it != end && (*it).samplePosition < i + m; ++it) midiIn ((*it).getMessage());
            step (inc * m, m);
            float b[8][32] {};                                             // accords, basse, melodie, batterie (G, D)
            const float mg = juce::jlimit (0.0f, 1.0f, c.morph); morphS += (mg - morphS) * 0.12f;
            const float gA = std::cos (morphS * 1.5707963f), gB = std::sin (morphS * 1.5707963f);
            chord.render (b[0], b[1], b[2], b[3], m, djMorph ? gA : 1, djMorph ? gB : 1);
            if (c.voc) vocoder.process (b[0], b[1], side != nullptr ? side + i : nullptr, m, c.vocForm, c.vocBreath, c.vocDry); else vocoder.idle();
            leadS.render (b[4], b[5], b[2], b[3], m);
            for (int t = 0; t < 6; ++t)
            {
                auto& k = trk[t]; if (! k.syn.active()) continue;
                float x[4][32] {}; k.syn.render (x[0], x[1], x[2], x[3], m);
                const int o = k.d.part == pLead ? 4 : 0; const float tg = c.mute[t] ? 0 : c.lvl[t];
                for (int j = 0; j < m; ++j) { k.g += (tg - k.g) * 0.004f; b[o][j] += x[0][j] * k.g; b[o + 1][j] += x[1][j] * k.g; b[2][j] += x[2][j] * k.g; b[3][j] += x[3][j] * k.g; }
            }
            drums.render (b[6], b[7], m);
            fxA.process (b[0], b[1], m, c.fx); fxB.process (b[4], b[5], m, c.fx);
            const float vt = c.volume * (c.line ? 0.316f : 1.0f);
            for (int j = 0; j < m; ++j)
            {
                volS += (vt - volS) * 0.002f;
                for (int p = 0; p < 4; ++p)
                {
                    partS[p] += (c.part[p] - partS[p]) * 0.002f; const float g = volS * partS[p] * (p == pBass ? 1.15f : p == pDrum ? 0.95f : 1.0f);
                    const int o = out[p + 1][0] != nullptr ? p + 1 : 0;
                    out[o][0][i + j] += b[p * 2][j] * g; out[o][1][i + j] += b[p * 2 + 1][j] * g;
                }
            }
            if (side != nullptr && sampleState.load (std::memory_order_relaxed) == 1) recordSample (side + i, m);
        }
        for (int o = 0; o < 5; ++o) if (out[o][0] != nullptr) for (int ch = 0; ch < 2; ++ch) for (int j = 0; j < n; ++j) { float& x = out[o][ch][j]; if (std::abs (x) > 0.8f) x = (x > 0 ? 1.0f : -1.0f) * (0.8f + 0.2f * std::tanh ((std::abs (x) - 0.8f) * 5.0f)); }
        if (side != nullptr) { float pk = 0; for (int j = 0; j < n; ++j) pk = juce::jmax (pk, std::abs (side[j])); float o = disp.inLevel.load(); while (pk > o && ! disp.inLevel.compare_exchange_weak (o, pk)) {} }
        publish();
    }
    bool djMorph = false;                                                   // pedale de passage d'un accord a l'autre (MIDI Learn sur Morph)
    // rendu hors temps reel et ouverture de projet : les banques des sons utilises sont chargees avant de jouer
    void loadBanks() { for (auto* p : { chord.patch, leadS.patch, trk[0].syn.patch, trk[1].syn.patch, trk[2].syn.patch, trk[3].syn.patch, trk[4].syn.patch, trk[5].syn.patch }) if (p->eng == MS) for (auto& y : p->lay) if (y.bank >= 0) banks->loadNow (y.bank); }
    bool offline = false; juce::SharedResourcePointer<BankStore> banks;
    bool sampleLoaded() const { return smp != nullptr; }

private:
    struct Trk { TrackData d; int st = tEmpty; double start = 0, end = -1; int idx = 0; double last = 0; bool dirty = false; Synth syn; float g = 1; int shift = 0; };
    struct Pend { int at = -1; uint8_t part = 0, note = 0; float vel = 0; int grp = 0; };

    // ------------------------------------------------------------------ notes jouees : son + sortie MIDI + enregistrement + capture
    void emit (int type, int part, int note, float vel, int grp = 0)
    {
        if (type == 2) { drums.hit (cfg.kit, note, vel); disp.drum.store (((disp.drum.load() >> 3) + 1) << 3 | note); }
        else
        {
            auto& w = heldMap[part][note >> 5]; const uint32_t b = 1u << (note & 31); if (type == 0 && grp == 0 && ! (w & b)) return;      // jamais de relache sans attaque
            auto& s = part == pLead ? leadS : chord;
            if (type == 1) s.noteOn (note, vel, grp, part == pBass); else s.noteOff (note, grp);
            if (type) w |= b; else w &= ~b;
        }
        const int ch = type == 2 ? 10 : part == pBass ? 2 : part == pLead ? 3 : 1, nn = type == 2 ? drumGM[note] : note;
        if (type) midiOut->addEvent (juce::MidiMessage::noteOn (ch, nn, (juce::uint8) juce::jlimit (1, 127, (int) (vel * 127))), off);
        else midiOut->addEvent (juce::MidiMessage::noteOff (ch, nn), off);
        if (type == 2) midiOut->addEvent (juce::MidiMessage::noteOff (ch, nn), off);
        const Ev e { (float) 0, (uint8_t) type, (uint8_t) (type == 2 ? pDrum : part), (uint8_t) note, (uint8_t) juce::jlimit (1, 127, (int) (vel * 127)) };
        const auto r = ringN.load (std::memory_order_relaxed); ring[r % ringSize] = { mono, e }; ringN.store (r + 1, std::memory_order_release);
        auto& t = trk[sel];
        if (t.st == tArmed && t.end < 0 && type && ! hasBase() && t.start < 0) beginRec (t, beat);          // FREE : part au premier accord
        if (t.st == tRec && t.d.ev.size() < 4000)
        {
            auto x = e; x.t = (float) juce::jmax (0.0, beat - t.start); if (t.d.ev.empty() || (type && t.d.part == pChord && part == pLead && onlyOff (t))) t.d.part = type == 2 ? pDrum : part == pLead ? pLead : pChord;
            t.d.ev.push_back (x);
        }
    }
    static bool onlyOff (const Trk& t) { for (auto& e : t.d.ev) if (e.type) return false; return true; }

    // ------------------------------------------------------------------ accords
    int dirFor (int k) const { const int j = curJoy(); return j == 0 ? keyLock[k].load() : j; }
    int curJoy() const { return joyMidi > 0 ? joyMidi : joy.load (std::memory_order_relaxed); }
    Voicing voicing (int k, int dir)
    {
        const auto ch = applyJoy (baseChord (cfg.scale, k), cfg.joyMode, dir, cfg.scale);
        auto v = voice (ch, cfg.key, cfg.octave + keyOct[k], keyInv[k], cfg.spread, cfg.lead, cfg.clearLow, cfg.bass, cfg.joyMode == jClassic, lastV.n ? &lastV : nullptr);
        static const int mx[4] = { 6, 4, 2, 1 }; if (v.n > mx[cfg.voices]) v.n = mx[cfg.voices];
        showChord (ch, k, v); return v;
    }
    void showChord (const Chord& c, int k, const Voicing& v)
    {
        disp.root = (cfg.key + c.root) % 12; disp.type = c.type; disp.degree = k; disp.bass = v.bass;
        uint32_t w[4] {}; for (int i = 0; i < v.n; ++i) w[v.note[i] >> 5] |= 1u << (v.note[i] & 31); if (v.bass >= 0) w[v.bass >> 5] |= 1u << (v.bass & 31);
        for (int i = 0; i < 4; ++i) disp.notes[i] = w[i]; disp.serial.fetch_add (1);
    }
    float hum (float v) { return juce::jlimit (0.05f, 1.0f, v * (1.0f + cfg.human * 0.45f * rng())); }
    void chordOn (const Voicing& v, float vel, float strumMs, int grp = 0)
    {
        live = v; liveGrp = grp;
        if (v.bass >= 0) emit (1, pBass, v.bass, hum (vel), 0);
        for (int i = 0; i < v.n; ++i)
        {
            const int j = strumMs > 0 && strumUp ? v.n - 1 - i : i;
            float d = strumMs > 0 ? strumMs * (float) i / (float) juce::jmax (1, v.n - 1) * (1 + cfg.human * 0.5f * rng()) * 0.001f * sr : cfg.human * 0.012f * sr * (0.5f + 0.5f * rng()) * (i ? 1.0f : 0.0f);
            const float ve = hum (vel * (strumMs > 0 ? (0.86f + 0.14f * (float) i / (float) juce::jmax (1, v.n - 1)) : 1.0f));
            if (d < 16) emit (1, pChord, v.note[j], ve, grp);
            else for (auto& p : pend) if (p.at < 0) { p = { (int) d, pChord, (uint8_t) v.note[j], ve, grp }; break; }
        }
        lastV = v; for (int i = 0; i < lastV.n; ++i) lastV.note[i] -= 12 * (cfg.octave);
    }
    void chordOff()
    {
        for (auto& p : pend) p.at = -1;
        for (int i = 0; i < live.n; ++i) emit (0, pChord, live.note[i], 0, liveGrp);
        if (live.bass >= 0) emit (0, pBass, live.bass, 0, 0);
        live = {};
    }
    void arpOff() { if (arpNote >= 0) { emit (0, pChord, arpNote, 0); arpNote = -1; } }

    // ------------------------------------------------------------------ appui / relache d'une touche d'accord
    void press (int k, float vel)
    {
        k = juce::jlimit (0, 6, k); bool had = false; for (int i = 0; i < heldN; ++i) had |= held[i] == k;
        if (! had && heldN < 7) held[heldN++] = k;
        heldVel = vel; showKeys();
        const float q = quantBeats (cfg.quant);
        if (q > 0 && run && cfg.mode <= mRepeat && cfg.mode != mLead)
        {
            const double ph = beat / q - std::floor (beat / q);
            if (ph > 0.15) { qKey = k; qAt = std::ceil (beat / q) * q; return; }
        }
        fire (k, vel);
    }
    void fire (int k, float vel)
    {
        switch (cfg.mode)
        {
            case mPlay: case mSample: chordOff(); cur = k; chordOn (voicing (k, dirFor (k)), vel, 0); break;
            case mStrum: chordOff(); cur = k; chordOn (voicing (k, dirFor (k)), vel, cfg.strum); strumUp = cfg.human > 0.5f && ! strumUp; break;
            case mLead: leadOff(); cur = k; leadOn (k, vel); break;
            case mDrone:
                if (djMorph)
                {
                    const int side = morphS > 0.5f ? 1 : 2;                // le nouvel accord prend le cote silencieux, la pedale l'amene
                    auto& v = side == 1 ? droneA : droneB; for (int i = 0; i < v.n; ++i) emit (0, pChord, v.note[i], 0, side); if (v.bass >= 0) emit (0, pBass, v.bass, 0, 0);
                    v = voicing (k, dirFor (k)); chordOn (v, vel, 0, side); live = {}; cur = k;
                }
                else if (cur == k && live.n) { chordOff(); cur = -1; } else { chordOff(); cur = k; chordOn (voicing (k, dirFor (k)), vel, 0); }
                break;
            case mArp: case mRepeat: if (cur < 0) { arpIdx = 0; nextStep = beat; nextPulse = beat; } cur = k; arpV = voicing (k, dirFor (k)); stepVel = vel; if (live.bass >= 0 && live.bass != arpV.bass) { emit (0, pBass, live.bass, 0, 0); live.bass = -1; } if (cfg.mode == mArp && cfg.arpLayer == 1) { chordOff(); chordOn (arpV, vel * 0.7f, 0); } break;
            case mSeq:
                if (! seqRun)
                {
                    const int s = juce::jlimit (0, 15, seqCursor.load()); const int d = dirFor (k);
                    seq[s] = 1u | (uint32_t) k << 1 | (uint32_t) d << 4; if (s >= seqLen) seqLen = s + 1; seqCursor = juce::jmin (15, s + 1);
                    chordOff(); cur = k; chordOn (voicing (k, d), vel, 0);
                }
                break;
            case mDrums: emit (2, pDrum, k, hum (vel)); drumKey = k; nextStep = beat; break;
            default: chordOff(); cur = k; chordOn (voicing (k, dirFor (k)), vel, 0); break;
        }
    }
    void lift (int k)
    {
        for (int i = 0; i < heldN; ++i) if (held[i] == k) { for (int j = i; j < heldN - 1; ++j) held[j] = held[j + 1]; --heldN; break; }
        showKeys(); if (qKey == k) { qKey = -1; fire (k, heldVel); }
        if (sustain) return;
        if (drumKey == k) drumKey = heldN ? held[heldN - 1] : -1;
        if (cfg.mode == mDrone || cfg.mode == mDrums) return;
        if (cur != k) return;
        if (heldN > 0 && (cfg.mode == mArp || cfg.mode == mRepeat || cfg.mode == mLead)) { fire (held[heldN - 1], heldVel); return; }
        endChord();
    }
    void endChord() { if (seqRun) return; chordOff(); arpOff(); leadOff(); cur = -1; }
    void showKeys() { uint32_t b = 0; for (int i = 0; i < heldN; ++i) b |= 1u << held[i]; keyBits = b; }
    void leadOn (int k, float vel)
    {
        static const int sh[9] = { 0, 12, 12, 1, 1, -12, -12, -1, -1 };
        const int note = 60 + cfg.key + degreeRoot (cfg.scale, k) + 12 * (cfg.octave + keyOct[k]) + sh[joy8 (dirFor (k))];
        leadN = juce::jlimit (12, 115, note); Chord c; c.root = note - cfg.key; c.root = ((c.root % 12) + 12) % 12; c.type = Power; Voicing v; v.n = 1; v.note[0] = leadN; showChord (c, k, v);
        disp.type = -1; emit (1, pLead, leadN, hum (vel));
    }
    void leadOff() { if (leadN >= 0) { emit (0, pLead, leadN, 0); leadN = -1; } }
    void retrigger()                                                        // joystick, tonalite : l'accord tenu change tout de suite
    {
        if (cur < 0 || seqRun) return;
        if (cfg.mode == mLead) { if (leadN >= 0) { leadOff(); leadOn (cur, heldVel); } return; }
        if (cfg.mode == mArp || cfg.mode == mRepeat) { arpV = voicing (cur, dirFor (cur)); if (cfg.mode == mArp && cfg.arpLayer == 1) { chordOff(); chordOn (arpV, heldVel * 0.7f, 0); } return; }
        if (live.n) { const auto v = voicing (cur, dirFor (cur)); bool same = v.n == live.n && v.bass == live.bass; for (int i = 0; i < v.n && same; ++i) same = v.note[i] == live.note[i]; if (! same) { chordOff(); chordOn (v, heldVel, cfg.mode == mStrum ? cfg.strum : 0); } }
    }
    void leaveMode()
    {
        stopSeq(); chordOff(); arpOff(); leadOff(); cur = -1; drumKey = -1; qKey = -1;
        for (auto* v : { &droneA, &droneB }) { for (int i = 0; i < v->n; ++i) emit (0, pChord, v->note[i], 0, v == &droneA ? 1 : 2); if (v->bass >= 0) emit (0, pBass, v->bass, 0, 0); *v = {}; }
    }
    void stopSeq() { if (seqRun) { seqRun = false; chordOff(); cur = -1; disp.step = -1; } }

    // ------------------------------------------------------------------ commandes et MIDI
    void handleCmds()
    {
        int s1, n1, s2, n2; fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1 + n2; ++i) command (cmds[(size_t) (i < n1 ? s1 + i : s2 + i - n1)]);
        fifo.finishedRead (n1 + n2);
    }
    void command (const CmdMsg& m)
    {
        switch (m.c)
        {
            case Cmd::keyDown: press (m.a, m.b); break;
            case Cmd::keyUp: lift (m.a); break;
            case Cmd::joyClick: stickClick(); break;
            case Cmd::loopClick: sel = juce::jlimit (0, 5, m.a); loopClick(); break;
            case Cmd::loopSelect: if (trk[sel].st != tRec) sel = juce::jlimit (0, 5, m.a); break;
            case Cmd::loopSound: { auto& t = trk[juce::jlimit (0, 5, m.a)]; t.syn.allOff(); if (t.d.part == pDrum) t.d.kit = juce::jlimit (0, numKits - 1, (int) m.b); else t.d.sound = m.b >= sampleSound ? (int) sampleSound : juce::jlimit (0, numFactorySounds - 1, (int) m.b); t.dirty = true; break; }
            case Cmd::loopClear: clearTrack (juce::jlimit (0, 5, m.a)); break;
            case Cmd::loopClearAll: for (int t = 0; t < 6; ++t) clearTrack (t); sel = 0; break;
            case Cmd::capture: captureLast(); break;
            case Cmd::transport: run = ! run; if (run && ! hostWas) beat = std::floor (beat / 4) * 4; resync(); break;
            case Cmd::seqClick: toggleSeq(); break;
            case Cmd::seqCursor: seqCursor = juce::jlimit (0, 15, m.a); break;
            case Cmd::seqClear: for (auto& s : seq) s = 0; seqLen = 8; seqCursor = 0; break;
            case Cmd::sampleRec: if (sampleState.load() == 0) { sampleN = 0; sampleWait = true; sampleState = 1; } else if (sampleState.load() == 1) sampleState = sampleN.load() > 2000 ? 2 : 0; break;
            case Cmd::panic: blackN = 0; joyMidi = 0; chord.panic(); leadS.panic(); for (auto& t : trk) t.syn.panic(); heldN = 0; showKeys(); cur = -1; live = {}; arpNote = leadN = -1; break;
            case Cmd::tap: break;
        }
    }
    void stickClick()
    {
        if (heldN > 0 && cfg.mode != mDrums) { const int k = held[heldN - 1]; keyLock[k] = keyLock[k].load() ? 0 : curJoy(); return; }   // verrou d'accord
        if (cfg.mode == mSeq) toggleSeq(); else loopClick();
    }
    void toggleSeq() { if (seqRun) stopSeq(); else { chordOff(); seqRun = true; seqPos = -1; if (! run) { run = true; beat = std::floor (beat / 4) * 4; } nextStep = hostWas ? std::ceil (beat / rate2Beats (cfg.stepRate) - 0.02) * rate2Beats (cfg.stepRate) : beat; } }

    void target (int tg, float v)                                           // v = 0..1
    {
        if (tg >= tgKey1 && tg < tgKey1 + 7) { if (v > 0) press (tg - tgKey1, juce::jmax (0.15f, v)); else lift (tg - tgKey1); }
        else if (tg == tgStickX || tg == tgStickY)
        {
            (tg == tgStickX ? jx : jy) = v * 2 - 1; const float r = jx * jx + jy * jy;
            const int d = r < 0.2f ? 0 : joyDirAt (jx, jy, joyMidi, true); if (d != joyMidi) { joyMidi = d; joyChanged(); }
        }
        else if (tg == tgSustain) { const bool s = v >= 0.5f; if (sustain && ! s) { sustain = false; if (heldN == 0 && cfg.mode != mDrone) endChord(); } sustain = s; }
        else if (v >= 0.5f)
        {
            if (tg == tgStickClick) stickClick(); if (tg == tgCapture) captureLast(); if (tg == tgTransport) command ({ Cmd::transport, 0, 0 });
            if (tg >= tgBtnKey && tg <= tgBtnMode) uiButton = tg - tgBtnKey + 1;
        }
    }
    void joyChanged() { if (cfg.mode != mDrums) retrigger(); }
    void midiIn (const juce::MidiMessage& m)
    {
        if (m.isController())
        {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (learnArmed.load()) { learnGot = c; return; }
            const int tg = learnCC[c].load(); if (tg == 0) { if (c == 120 || c == 123) command ({ Cmd::panic, 0, 0 }); return; }
            if (tg >= tgParam) { ccParam[c] = (float) v / 127.0f; ccParamNew[c] = true; }
            else if (tg >= tgKey1 && tg < tgKey1 + 7) { const bool on = v >= 64; if (on != ccKey[c]) { ccKey[c] = on; target (tg, on ? 0.85f : 0); } }
            else if (tg >= tgStickClick && tg != tgSustain) { const bool on = v >= 64; if (on != ccKey[c]) { ccKey[c] = on; target (tg, on ? 1.0f : 0); } }
            else target (tg, (float) v / 127.0f);
        }
        else if (m.isPitchWheel()) { const float b = ((float) m.getPitchWheelValue() - 8192.0f) / 4096.0f; chord.ctl.bend = leadS.ctl.bend = b; }
        else if (m.isNoteOnOrOff())
        {
            const int n = m.getNoteNumber(); const bool on = m.isNoteOn(); const float v = on ? m.getFloatVelocity() : 0;
            if (learnArmed.load()) { if (on) learnGot = 128 + n; return; }
            if (const int tg = learnNote[n].load(); tg > 0) { if (tg >= tgParam) { if (on) { noteParam (tg); } } else target (tg, v); return; }
            if (! on && kbRole[n] == 0) return;
            const bool chords = on ? (cfg.kbd == 1 || (cfg.kbd == 0 && n < cfg.split)) : kbRole[n] == 1, mel = on ? (cfg.kbd == 2 || (cfg.kbd == 0 && n >= cfg.split)) : kbRole[n] == 2;
            if (chords)
            {
                static const int map[12] = { 0, -1, 1, -2, 2, 3, -3, 4, -4, 5, -5, 6 };       // blanches = accords 1 a 7, noires = joystick
                const int r = map[n % 12]; kbRole[n] = on ? 1 : 0;
                if (r >= 0) { if (on) press (r, v); else lift (r); } else blackKey (n, on);
            }
            else
            {
                if (on) { const int q = mel ? snapToScale (n, cfg.key, cfg.scale) : n; kbNote[n] = (uint8_t) q; kbRole[n] = mel ? 2 : 3; emit (1, mel ? pLead : pChord, q, v); }
                else { emit (0, kbRole[n] == 2 ? pLead : pChord, kbNote[n], 0); kbRole[n] = 0; }
            }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) command ({ Cmd::panic, 0, 0 });
    }
    // Touches noires = joystick, sens horaire. Cinq par octave pour dix directions : l'octave sous do 4 donne haut -> bas (min, 7, maj7, 9, sus4),
    // l'octave voisine joue l'autre cote (6, dim, aug, quinte, add9), sans doublon, et ainsi de suite une octave sur deux.
    // Deux noires voisines ensemble, sans changer d'octave : do# + re# = aug, fa# + sol# = dim, sol# + la# = 6.
    void blackKey (int n, bool on)
    {
        int k = 0; while (k < blackN && black[k] != n) ++k;
        if (k < blackN) { for (; k < blackN - 1; ++k) black[k] = black[k + 1]; --blackN; }
        if (on) { if (blackN == 8) { for (int i = 0; i < 7; ++i) black[i] = black[i + 1]; --blackN; } black[blackN++] = n; }
        int d = 0;
        if (blackN > 0) d = blackDir (black[blackN - 1]);
        if (blackN > 1 && (black[blackN - 1] / 12) == (black[blackN - 2] / 12) && (black[blackN - 1] / 12) % 2 == 0)
        {
            const int a = blackDir (black[blackN - 2]), lo = juce::jmin (a, d), hi = juce::jmax (a, d);
            if (lo == 1 && hi == 2) d = 8; else if (lo == 3 && hi == 4) d = 7; else if (lo == 4 && hi == 5) d = 6;
        }
        if (d != joyMidi) { joyMidi = d; joyChanged(); }
    }
    static int blackDir (int n) { static const int o[12] = { 0, 0, 0, 1, 0, 0, 2, 0, 3, 0, 4, 0 }; return o[n % 12] + ((n / 12) % 2 ? 6 : 1); }
    int black[8] {}, blackN = 0;
    void noteParam (int tg) { noteParamTg = tg; }
public:
    std::atomic<int> noteParamTg { 0 };
private:
    // ------------------------------------------------------------------ looper
    bool hasBase() const { return baseLen > 0; }
    void beginRec (Trk& t, double at)
    {
        t.st = tRec; t.start = at; t.d.ev.clear(); t.d.key = cfg.key; t.d.sound = cfg.mode == mSample && smp != nullptr ? sampleSound : cfg.mode == mLead && cfg.leadSound > 0 ? cfg.leadSound - 1 : cfg.sound; t.d.kit = cfg.kit; t.d.part = cfg.mode == mLead ? pLead : pChord;
        for (int p = 0; p < 3; ++p) for (int n = 0; n < 128; ++n) if (heldMap[p][n >> 5] >> (n & 31) & 1) t.d.ev.push_back ({ 0, 1, (uint8_t) p, (uint8_t) n, 96 });
        run = true;
    }
    void finishRec (Trk& t, double len)
    {
        t.d.len = (float) len; if (! hasBase()) { baseLen = len; origin = t.start; }
        uint32_t on[3][4] {}; for (auto& e : t.d.ev) { if (e.type == 2) continue; auto& w = on[e.part][e.note >> 5]; const uint32_t b = 1u << (e.note & 31); if (e.type) w |= b; else w &= ~b; if (e.t >= len) e.t = (float) len - 0.002f; }
        for (int p = 0; p < 3; ++p) for (int n = 0; n < 128; ++n) if (on[p][n >> 5] >> (n & 31) & 1) t.d.ev.push_back ({ (float) len - 0.001f, 0, (uint8_t) p, (uint8_t) n, 0 });
        place (t);
    }
    void place (Trk& t)
    {
        std::stable_sort (t.d.ev.begin(), t.d.ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
        t.st = t.d.ev.empty() ? tEmpty : tPlay; t.end = -1; seek (t); t.dirty = true;
        for (int i = 1; i <= 6; ++i) { const int s = (sel + i) % 6; if (trk[s].st == tEmpty) { sel = s; break; } }
        if (t.st == tEmpty) { bool any = false; for (auto& x : trk) any |= x.st == tPlay; if (! any) baseLen = 0; }
    }
    double posOf (const Trk& t) const { double p = std::fmod (beat - origin, (double) t.d.len); return p < 0 ? p + t.d.len : p; }
    void seek (Trk& t) { t.syn.allOff(); if (t.d.len <= 0) return; t.last = posOf (t); t.idx = 0; while (t.idx < (int) t.d.ev.size() && t.d.ev[(size_t) t.idx].t < t.last) ++t.idx; }
    void resync() { for (auto& t : trk) if (t.st == tPlay) seek (t); idx16 = (int64_t) std::ceil (beat * 4 - 0.001); if (cur >= 0 || seqRun) nextStep = juce::jmin (nextStep, beat); if (seqRun) nextStep = std::ceil (beat / rate2Beats (cfg.stepRate) - 0.02) * rate2Beats (cfg.stepRate); nextPulse = beat; }
    void loopClick()
    {
        auto& t = trk[sel];
        switch (t.st)
        {
            case tEmpty:
                t.st = tArmed; t.end = -1;
                if (hasBase()) { t.start = origin + std::ceil ((beat - origin) / baseLen - 1e-6) * baseLen; run = true; }
                else if (cfg.loopLen > 0) { if (! run) { run = true; beat = std::floor (beat / 4) * 4; } t.start = std::ceil (beat / 4 - 1e-6) * 4 + (hostWas ? 0 : (std::fmod (beat, 4.0) < 0.01 ? 4 : 0)); counting = true; lastCount = (int) std::floor (beat) - 1; }
                else t.start = -1;
                break;
            case tArmed: t.st = tEmpty; counting = false; break;
            case tRec:
                if (! hasBase()) { double l = beat - t.start; if (hostWas || cfg.beatOn || cfg.metro) l = juce::jmax (1.0, std::round (l)); finishRec (t, juce::jmax (0.25, l)); }
                else t.end = t.start + juce::jmax (1.0, std::ceil ((beat - t.start) / baseLen - 0.06)) * baseLen;
                break;
            default: break;
        }
    }
    void clearTrack (int i)
    {
        auto& t = trk[i]; t.syn.allOff(); t.d.ev.clear(); t.d.len = 0; t.st = tEmpty; t.end = -1; t.dirty = true; counting = false; bool any = false; for (auto& x : trk) any |= x.st == tPlay || x.st == tRec;
        if (! any) baseLen = 0; sel = i;
    }
    void captureLast()                                                      // les 8 dernieres mesures jouees deviennent une piste
    {
        int dst = -1; for (int i = 0; i < 6; ++i) { const int s = (sel + i) % 6; if (trk[s].st == tEmpty) { dst = s; break; } }
        if (dst < 0) { disp.recFull.fetch_add (1); return; }
        const uint32_t e = ringN.load(), s0 = e > ringSize ? e - ringSize : 0; double first = -1;
        for (uint32_t i = s0; i < e; ++i) if (ring[i % ringSize].e.type && mono - ring[i % ringSize].m <= 32.0) { first = beat - (mono - ring[i % ringSize].m); break; }
        if (first < 0) { disp.capture.fetch_add (1); return; }
        const double t0 = hasBase() ? 0 : (std::floor (first / 4 + 0.03) * 4);
        double len = hasBase() ? baseLen * juce::jmax (1.0, std::ceil ((beat - first) / baseLen - 0.05)) : juce::jlimit (4.0, 32.0, std::ceil ((beat - t0) / 4 - 0.05) * 4);
        if (! hasBase()) { origin = t0; baseLen = len; }
        auto& t = trk[dst]; t.d.ev.clear(); t.d.len = (float) len; t.d.key = cfg.key; t.d.sound = cfg.sound; t.d.kit = cfg.kit; t.d.part = pChord; bool lead = false, ch = false, dr = false; uint32_t on[3][4] {};
        for (uint32_t i = s0; i < e && t.d.ev.size() < 3900; ++i)
        {
            const auto& r = ring[i % ringSize]; const double b = beat - (mono - r.m); if (b < beat - len || b < first - 0.001) continue;
            Ev x = r.e; if (x.type == 0) { auto& w = on[x.part][x.note >> 5]; if (! (w >> (x.note & 31) & 1)) continue; w &= ~(1u << (x.note & 31)); } else if (x.type == 1) on[x.part][x.note >> 5] |= 1u << (x.note & 31);
            double p = std::fmod (b - origin, len); if (p < 0) p += len; x.t = (float) p; t.d.ev.push_back (x); lead |= x.part == pLead; ch |= x.part <= pBass; dr |= x.type == 2;
        }
        double pe = std::fmod (beat - origin, len); if (pe < 0) pe += len;
        for (int p = 0; p < 3; ++p) for (int n = 0; n < 128; ++n) if (on[p][n >> 5] >> (n & 31) & 1) t.d.ev.push_back ({ (float) pe, 0, (uint8_t) p, (uint8_t) n, 0 });
        if (lead && ! ch) t.d.part = pLead; if (dr && ! ch && ! lead) t.d.part = pDrum;
        sel = dst; run = true; place (t); disp.capture.fetch_add (1);
    }
    void swapIncoming()
    {
        for (int i = 0; i < 6; ++i)
            if (auto* p = trackIn[i].load(); p != nullptr && trackOld[i].load() == nullptr)
            {
                trackIn[i].exchange (nullptr); auto& t = trk[i]; t.syn.allOff(); std::swap (t.d, *p); trackOld[i] = p; t.st = t.d.ev.empty() || t.d.len <= 0 ? tEmpty : tPlay; t.end = -1;
                if (t.st == tPlay && ! hasBase()) { baseLen = t.d.len; origin = 0; } if (t.st == tPlay) { float mn = t.d.len; for (auto& x : trk) if (x.st == tPlay) mn = juce::jmin (mn, x.d.len); baseLen = mn; seek (t); }
                bool any = false; for (auto& x : trk) any |= x.st != tEmpty; if (! any) baseLen = 0; t.dirty = true;
            }
        if (auto* s = sampleIn.load(); s != nullptr && sampleOld.load() == nullptr) { sampleIn.exchange (nullptr); chord.panic(); leadS.panic(); for (auto& t : trk) if (t.d.sound == sampleSound) t.syn.panic(); sampleOld = smp; smp = s; for (Synth* y : { &chord, &leadS }) y->ctl.smp = smp; }
    }
    void publish()
    {
        for (int i = 0; i < 6; ++i)
        {
            auto& t = trk[i];
            if (t.dirty && ! pubReady[i].load (std::memory_order_acquire))
            {
                pub[i].ev.assign (t.d.ev.begin(), t.d.ev.end()); pub[i].len = t.d.len; pub[i].key = t.d.key; pub[i].sound = t.d.sound; pub[i].kit = t.d.kit; pub[i].part = t.d.part; t.dirty = false;
                uint64_t map = 0; if (t.d.len > 0) for (auto& e : t.d.ev) if (e.type) map |= 1ull << juce::jlimit (0, 63, (int) (e.t / t.d.len * 64)); disp.tMap[i] = map;
                pubReady[i].store (true, std::memory_order_release);
            }
            disp.tState[i] = t.st; disp.tLen[i] = t.st == tRec ? (float) (t.end > 0 ? t.end - t.start : hasBase() ? baseLen : cfg.loopLen > 0 ? cfg.loopLen * 4 : 0) : t.d.len;
            disp.tPos[i] = t.st == tPlay && t.d.len > 0 ? (float) (posOf (t) / t.d.len) : t.st == tRec ? (float) (beat - t.start) : t.st == tArmed && t.start >= 0 ? (float) (beat - t.start) : 0.0f;
        }
        disp.sel = sel; disp.keys = keyBits | (seqRun && cur >= 0 ? 1u << cur : 0u) | (cfg.mode == mDrone && cur >= 0 ? 1u << cur : 0u); disp.run = run; disp.seqRun = seqRun; disp.bpm = cfg.bpm; disp.stick = curJoy(); disp.beat16 = (int) (((int64_t) std::floor (beat * 4)) & 63); monoNow = mono;
    }
    void recordSample (const float* s, int n)
    {
        int w = sampleN.load();
        for (int i = 0; i < n; ++i) { if (sampleWait && std::abs (s[i]) < 0.008f) continue; sampleWait = false; if (w < (int) sampleBuf.size()) sampleBuf[(size_t) w++] = s[i]; }
        sampleN = w; if (w >= (int) sampleBuf.size()) sampleState = 2;
    }

    // ------------------------------------------------------------------ horloge : un pas de 32 echantillons
    void step (double db, int m)
    {
        // joystick a l'ecran
        const int j = curJoy(); if (j != joyWas) { joyWas = j; joyChanged(); }
        for (auto& p : pend) if (p.at >= 0) { p.at -= m; if (p.at <= 0) { p.at = -1; emit (1, p.part, p.note, p.vel, p.grp); } }
        if (qKey >= 0 && beat >= qAt) { const int k = qKey; qKey = -1; fire (k, heldVel); }

        // arpege, repeat, sequenceur, batterie repetee
        const float sw = juce::jlimit (0.0f, 0.75f, cfg.swing);
        if (cfg.mode == mArp && cur >= 0)
        {
            const double r = rate2Beats (cfg.arpRate);
            if (nextStep - beat > 2 * r) nextStep = beat;
            if (arpNote >= 0 && beat >= arpEnd) arpOff();
            if (beat >= nextStep)
            {
                arpOff(); const int n = arpV.n + (arpV.bass >= 0 && cfg.arpPat == 5 ? 1 : 0); int i = 0; const int a = arpIdx++;
                switch (cfg.arpPat) { case 0: i = a % n; break; case 1: i = n - 1 - a % n; break; case 2: { const int q = juce::jmax (1, 2 * n - 2); const int z = a % q; i = z < n ? z : q - z; break; } case 3: { const int q = juce::jmax (1, 2 * n - 2); const int z = a % q; i = n - 1 - (z < n ? z : q - z); break; }
                                      case 4: i = (int) ((rng() * 0.5f + 0.5f) * (float) n) % n; break; default: { static const int f[8] = { 0, 2, 1, 3, 0, 3, 1, 2 }; i = f[a % 8] % n; } }
                const int note = cfg.arpPat == 5 && arpV.bass >= 0 && i == 0 ? arpV.bass + 12 : arpV.note[juce::jlimit (0, arpV.n - 1, cfg.arpPat == 5 && arpV.bass >= 0 ? i - 1 : i)];
                if (arpV.bass >= 0 && cfg.arpLayer != 1) { if (live.bass < 0) { live.bass = arpV.bass; emit (1, pBass, arpV.bass, hum (stepVel)); } }
                arpNote = note; emit (1, pChord, note, hum (stepVel * (a % 4 == 0 ? 1.0f : 0.82f)));
                const double g = std::floor (beat / r + 0.02) + 1; nextStep = g * r; if (nextStep - beat < 0.4 * r) nextStep += r;
                if (((int64_t) std::llround (nextStep / r)) & 1) nextStep += sw * r * 0.5; arpEnd = beat + r * 0.82;
            }
            if (cfg.arpLayer == 2 && beat >= nextPulse) { const auto b = live.bass; live.bass = -1; chordOff(); live.bass = b; auto v = arpV; v.bass = -1; chordOn (v, stepVel * 0.6f, 0); live.bass = b; nextPulse = std::floor (beat + 0.02) + 1; pulseEnd = beat + 0.4; }
            if (cfg.arpLayer == 2 && live.n && beat >= pulseEnd) { const auto b = live.bass; live.bass = -1; chordOff(); live.bass = b; }
        }
        if (cfg.mode == mRepeat && cur >= 0)
        {
            const double r = rate2Beats (cfg.repRate); if (nextStep - beat > 2 * r) nextStep = beat;
            if (live.n && beat >= arpEnd) chordOff();
            if (beat >= nextStep) { chordOff(); chordOn (arpV, stepVel * (((int64_t) std::floor (beat / r + 0.02)) % 4 == 0 ? 1.0f : 0.84f), 0); nextStep = (std::floor (beat / r + 0.02) + 1) * r; if (nextStep - beat < 0.4 * r) nextStep += r; if (((int64_t) std::llround (nextStep / r)) & 1) nextStep += sw * r * 0.5; arpEnd = beat + r * 0.55; }
        }
        if (seqRun && beat >= nextStep)
        {
            const double r = rate2Beats (cfg.stepRate); seqPos = (seqPos + 1) % juce::jlimit (1, 16, seqLen.load()); const uint32_t s = seq[seqPos]; disp.step = seqPos;
            chordOff(); if (s & 1) { cur = (int) (s >> 1 & 7); chordOn (voicing (cur, (int) (s >> 4 & 15)), 0.85f, cfg.human > 0.02f ? 18.0f : 0.0f); } else cur = -1;
            nextStep += r; if (nextStep < beat) nextStep = beat + r;
        }
        if (cfg.mode == mDrums && drumKey >= 0 && curJoy() > 0 && beat >= nextStep)
        {
            static const float rt[9] = { 1, 1, 0.5f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f, 0.25f }; const double r = rt[joy8 (curJoy())];
            if (nextStep > 0 && beat - nextStep < r) { if (drumArm) emit (2, pDrum, drumKey, hum (heldVel)); } drumArm = true;
            nextStep = (std::floor (beat / r + 0.02) + 1) * r;
        }
        if (drumKey < 0) drumArm = false;

        // rythmes, metronome, boucles
        if (run && cfg.beatOn)
        {
            const float s = juce::jlimit (0.0f, 0.7f, beat16Swing() + sw);
            while ((double) idx16 * 0.25 + ((idx16 & 1) ? s * 0.25 : 0) <= beat + 1e-9) { const int k = (int) (((idx16 % 64) + 64) % 64); for (int d = 0; d < numDrums; ++d) if (const float v = beatHit (cfg.style, cfg.var, d, k); v > 0) emit (2, pDrum, d, hum (v)); ++idx16; }
        }
        if ((cfg.metro && run) || counting) { const int b = (int) std::floor (beat + 1e-6); if (b != lastCount) { lastCount = b; drums.tick (b % 4 == 0); } }
        for (int i = 0; i < 6; ++i)
        {
            auto& t = trk[i];
            if (t.st == tArmed && t.start >= 0 && beat >= t.start) { counting = false; const double at = t.start; beginRec (t, at); if (! hasBase() && cfg.loopLen > 0) t.end = at + cfg.loopLen * 4; }
            if (t.st == tRec && t.end > 0 && beat >= t.end) { const double l = t.end - t.start; finishRec (t, l); }
            if (t.st == tPlay && run) playTrack (t);
        }
        beat += db; mono += db;
    }
    float beat16Swing() const { return hc::beat (cfg.style).swing; }
    void playTrack (Trk& t)
    {
        const double p = posOf (t); const int N = (int) t.d.ev.size(); int sh = cfg.key - t.d.key; if (sh > 6) sh -= 12; if (sh < -5) sh += 12;
        if (sh != t.shift) { t.syn.allOff(); t.shift = sh; }
        auto play = [&] (const Ev& e)
        {
            if (e.type == 2) { if (! cfgMute (t)) drums.hit (t.d.kit, e.note, (float) e.vel / 127.0f * t.g); return; }
            if (e.type) t.syn.noteOn (e.note + sh, (float) e.vel / 127.0f, 0, e.part == pBass); else t.syn.noteOff (e.note + sh);
        };
        if (p < t.last) { while (t.idx < N) play (t.d.ev[(size_t) t.idx++]); t.idx = 0; }
        while (t.idx < N && t.d.ev[(size_t) t.idx].t <= p) play (t.d.ev[(size_t) t.idx++]);
        t.last = p;
    }
    bool cfgMute (const Trk& t) const { return cfg.mute[&t - trk]; }

    Cfg cfg; float sr = 48000; Synth chord, leadS; Drums drums; Fx fxA, fxB; Vocoder vocoder; Rng rng; juce::MidiBuffer* midiOut = nullptr; int off = 0;
    std::array<CmdMsg, 256> cmds {}; juce::AbstractFifo fifo { 256 };
    double beat = 0, mono = 0, nextStep = 0, nextPulse = 0, pulseEnd = 0, arpEnd = 0, qAt = 0, origin = 0, baseLen = 0; int64_t idx16 = 0; bool run = false, hostWas = false, beatWas = false, seqRun = false, counting = false, sustain = false, strumUp = false, drumArm = false, sampleWait = false;
    int held[7] {}, heldN = 0, cur = -1, qKey = -1, drumKey = -1, arpIdx = 0, arpNote = -1, leadN = -1, joyWas = 0, joyMidi = 0, modeWas = -1, keyWas = -1, scaleWas = -1, liveGrp = 0, seqPos = -1, sel = 0, lastCount = -1; uint32_t keyBits = 0, heldMap[3][4] {};
    float heldVel = 0.8f, stepVel = 0.8f, jx = 0, jy = 0, volS = 0, partS[4] = { 1,1,1,1 }, morphS = 1; Voicing live, lastV, arpV, droneA, droneB; std::array<Pend, 32> pend;
    Trk trk[6]; Sample* smp = nullptr; uint8_t kbRole[128] {}, kbNote[128] {}; bool ccKey[128] {};
public:
    ~Engine() { delete smp; delete sampleIn.load(); delete sampleOld.load(); for (auto& t : trackIn) delete t.load(); for (auto& t : trackOld) delete t.load(); }
};
} // namespace hc
