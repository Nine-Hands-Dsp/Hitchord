#include <juce_audio_utils/juce_audio_utils.h>
#include <sstream>
#include <map>
#include <iostream>
#define private public
#include "PluginProcessor.h"
#include "PluginEditor.h"
#undef private
using namespace juce;
static int fails = 0; static void ck (bool b, const char* m) { std::printf ("%s %s\n", b ? "ok   " : "ECHEC", m); if (! b) ++fails; }
static void run (HitchordProcessor& p, double s, MidiBuffer m = {}) { AudioBuffer<float> b (2, 512); for (int i = 0; i < (int) (s * 48000 / 512); ++i) { p.processBlock (b, m); m.clear(); } p.timerCallback(); }
static Image shot (HitchordEditor& e, const String& f, float sc = 2) { for (int i = 0; i < 12; ++i) e.timerCallback(); Image im (Image::ARGB, roundToInt ((float) e.getWidth() * sc), roundToInt ((float) e.getHeight() * sc), true, SoftwareImageType()); { Graphics g (im); g.addTransform (AffineTransform::scale (sc)); e.paintEntireComponent (g, false); } if (f.isNotEmpty()) { File o (f); o.deleteFile(); FileOutputStream s (o); PNGImageFormat().writeImageToStream (im, s); } return im; }
static void key (HitchordProcessor& p, int k, bool on) { p.engine.post (on ? hc::Cmd::keyDown : hc::Cmd::keyUp, k, 0.8f); run (p, 0.1); }
static void set (HitchordProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
int main (int c, char** v)
{
    ScopedJuceInitialiser_GUI gui; const String out = c > 1 ? v[1] : "/tmp/shots"; File (out).createDirectory();
    auto pp = std::make_unique<HitchordProcessor>(); auto& p = *pp; p.prepareToPlay (48000, 512); run (p, 0.1);
    auto ed = std::unique_ptr<HitchordEditor> (static_cast<HitchordEditor*> (p.createEditor())); ed->setSize (roundToInt (900 * L::W / L::H), 900); ed->renderNow();
    auto snap = [&] (const char* n) { shot (*ed, out + "/" + n + ".png", 1.5f); };
    snap ("01_accueil"); p.engine.joy = 3; key (p, 0, true); snap ("02_cmaj7"); key (p, 0, false); p.engine.joy = 0; run (p, .2);
    for (auto& [pg, n] : std::vector<std::pair<int, const char*>> { { 1, "10_key" }, { 2, "11_chords" }, { 3, "12_setup" }, { 4, "13_sounds" }, { 5, "14_fx" }, { 6, "15_shape" }, { 7, "16_modes" }, { 8, "17_play" }, { 9, "18_beats" }, { 10, "19_mix" } }) { ed->setPage (pg); snap (n); }
    // looper
    p.engine.post (hc::Cmd::loopClick, 0); for (int k : { 0, 5, 3, 4 }) { key (p, k, true); run (p, 1.2); key (p, k, false); } p.engine.post (hc::Cmd::loopClick, 0); run (p, 1); set (p, "sound", 1); p.engine.post (hc::Cmd::loopClick, 1); run (p, 6); key (p, 2, true); run (p, 0.5); ed->setPage (11); snap ("20_looper"); key (p, 2, false); p.engine.post (hc::Cmd::loopClick, 1); run (p, 8);
    ck (p.tracks[0].ev.size() > 10, "piste publiee"); ck (p.writeMidi (File (out + "/loops.mid"), -1), "export MIDI des boucles"); ck (p.writeRecentMidi (File (out + "/take.mid")), "export MIDI des dernieres mesures");
    { MidiFile mf; FileInputStream in (File (out + "/loops.mid")); ck (mf.readFrom (in) && mf.getNumTracks() >= 2, "fichier MIDI relisible"); bool ok = true; for (int t = 0; t < mf.getNumTracks(); ++t) { auto s = *mf.getTrack (t); s.updateMatchedPairs(); for (auto* e : s) if (e->message.isNoteOn() && e->noteOffObject == nullptr) ok = false; } ck (ok, "aucune note bloquee dans le MIDI"); }
    p.engine.post (hc::Cmd::loopSound, 0, 5); run (p, .1); run (p, .1); ck (p.tracks[0].sound == 5, "son d'une boucle change apres coup");
    { HitchordProcessor q; auto l = q.getBusesLayout(); l.inputBuses.getReference (0) = AudioChannelSet::stereo(); ck (q.setBusesLayout (l), "entree Sample In activable"); q.prepareToPlay (48000, 512); AudioBuffer<float> bf (2, 512); double ph = 0; float pk = 0; auto feed = [&] (int blocks, bool tone, MidiBuffer m) { for (int b = 0; b < blocks; ++b) { for (int i = 0; i < 512; ++i) { ph += 220.0 / 48000; const float x = tone ? 0.3f * (float) std::sin (6.283185307 * ph) : 0.0f; bf.setSample (0, i, x); bf.setSample (1, i, x); } q.processBlock (bf, m); m.clear(); pk = jmax (pk, bf.getMagnitude (0, 512)); } q.timerCallback(); };
      set (q, "mode", 9); feed (4, false, {}); q.engine.post (hc::Cmd::sampleRec); feed (120, true, {}); q.engine.post (hc::Cmd::sampleRec); feed (4, false, {}); feed (4, false, {}); ck (q.sampleView != nullptr && std::abs (q.sampleView->root - 57.0f) < 0.1f, "sample : la 220 Hz detecte"); pk = 0; q.engine.post (hc::Cmd::keyDown, 0, .8f); feed (20, false, {}); ck (pk > 0.05f, "le sample joue en accord"); MemoryBlock mb; q.getStateInformation (mb); HitchordProcessor z; z.prepareToPlay (48000, 512); z.setStateInformation (mb.getData(), (int) mb.getSize()); ck (z.sampleView != nullptr && z.sampleView->data.size() == q.sampleView->data.size(), "sample sauve avec le projet"); }
    ed->setPage (0); set (p, "mode", 6); for (int k : { 0, 5, 3, 4, 2, 5, 1, 4 }) { p.engine.joy = k % 2 ? 4 : 3; key (p, k, true); key (p, k, false); } p.engine.joy = 0; run (p, .1); snap ("21_seq"); ck (p.writeSeqMidi (File (out + "/seq.mid")), "export MIDI du sequenceur"); set (p, "mode", 7); key (p, 2, true); snap ("22_drums"); key (p, 2, false); set (p, "mode", 9); snap ("23_sample"); set (p, "mode", 0);
    // etat du projet
    p.learn (hc::tgKey1 + 2); { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 21, 100), 0); run (p, 0.05, m); run (p, .05); } ck (p.mappingText (hc::tgKey1 + 2) == "CC 21", "MIDI Learn d'une touche"); p.learn (hc::tgParam + p.apvts.getParameter ("cutoff")->getParameterIndex()); { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 11, 64), 0); run (p, .05, m); } { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 11, 32), 0); run (p, .05, m); } ck (std::abs (p.val ("cutoff") - 32 / 127.f) < .01f, "pedale sur le filtre");
    { MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 21, 127), 0); run (p, .1, m); ck (p.engine.disp.keys.load() == 4, "CC joue l'accord 3"); m.clear(); m.addEvent (MidiMessage::controllerEvent (1, 21, 0), 0); run (p, .1, m); ck (p.engine.disp.keys.load() == 0, "CC relache l'accord 3"); }
    set (p, "sound", 14); p.engine.keyLock[1] = 4; ed->applySkin ("brick"); MemoryBlock mb; p.getStateInformation (mb); { HitchordProcessor q; q.prepareToPlay (48000, 512); q.setStateInformation (mb.getData(), (int) mb.getSize()); run (q, .2); run (q, .2); ck (q.val ("sound") == 14 && q.engine.keyLock[1] == 4 && q.tracks[0].ev.size() == p.tracks[0].ev.size() && q.mappingText (hc::tgKey1 + 2) == "CC 21" && q.uiState["skin"].toString() == "brick", "projet recharge a l'identique"); ck (q.engine.disp.tState[0].load() == hc::tPlay, "boucles rechargees"); }
    p.engine.keyLock[1] = 0; p.engine.post (hc::Cmd::loopClearAll); p.forgetAll(); p.loadFactory (0); run (p, .2);
    // skins
    p.engine.joy = 3; key (p, 0, true); for (auto& s : factorySkins()) { ed->applySkin (s.id); ed->renderNow(); for (int i = 0; i < 5; ++i) ed->timerCallback(); snap ((String ("30_skin_") + s.id).toRawUTF8()); } key (p, 0, false); p.engine.joy = 0; ed->applySkin ("ink"); ed->renderNow();
    // presets : nom affiche, ni ligne d'etat ni etoile ; puis reglage : ligne d'etat + etoile
    for (int i = 0; i < (int) factoryPresets().size(); ++i) { p.loadFactory (i); run (p, .02); ed->timerCallback(); if (ed->statusText.isNotEmpty() || ed->edited) { ck (false, "preset sans ligne d'etat"); break; } } set (p, "reverbamt", .9f); ed->timerCallback(); ck (ed->statusText.isNotEmpty() && ed->edited, "reglage : ligne d'etat + etoile"); snap ("24_status"); ed->statusUntil = 0; ed->timerCallback(); p.loadFactory (0); ed->timerCallback();
    { auto a = shot (*ed, ""), b = shot (*ed, ""); int d = 0; for (int y = 0; y < a.getHeight(); y += 3) for (int x = 0; x < a.getWidth(); x += 3) d += a.getPixelAt (x, y) != b.getPixelAt (x, y); ck (d == 0, "au repos, image strictement stable (aucun scintillement)"); ed->pendingPaint = false; for (int i = 0; i < 60; ++i) ed->timerCallback(); ck (! ed->pendingPaint, "au repos, aucun redessin"); }
    // taille par defaut 60 %
    ed->setSize (770, 495); ed->renderNow(); key (p, 5, true); shot (*ed, out + "/40_taille60.png", 1); ed->setPage (5); shot (*ed, out + "/41_taille60_fx.png", 1); key (p, 5, false); ck (ed->getWidth() == 770 && ed->getHeight() == 495, "fenetre 770 x 495");
    { auto t = Time::getMillisecondCounterHiRes(); ed->rebuildArt(); std::printf ("recoloration %.0f ms\n", Time::getMillisecondCounterHiRes() - t); }
    ed = nullptr; pp = nullptr; std::printf ("%d echec(s)\n", fails); return fails;
}
