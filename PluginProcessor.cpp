#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "NineHandsFolder.h"
#include <map>
using namespace juce;

// ------------------------------------------------------------------------------------------------ parametres
namespace
{
enum Id { iVolume, iSound, iKey, iScale, iOctave, iMode, iJoyMode, iLead, iSpread, iClear, iBass, iGlide, iEnv, iAttack, iRelease, iVoices, iStereo, iHuman, iStrum, iArpPat, iArpRate, iArpLayer, iRepRate, iStepRate,
          iSwing, iQuant, iBpm, iSync, iBeatOn, iStyle, iVar, iKit, iMetro, iLoopLen, iLeadSound, iMorph, iKbd, iSplit, iLine, iRev, iRevA, iDel, iDelA, iCho, iChoA, iFla, iFlaA, iDrv, iDrvA, iTap, iTapA, iTre, iTreA,
          iLfo, iFilt, iCut, iRes, iL1, iL2, iL3, iL4, iL5, iL6, iM1, iM2, iM3, iM4, iM5, iM6, iPChord, iPBass, iPLead, iPDrum, iVocF, iVocB, iVocD, numIds };
const char* const ids[numIds] = { "volume","sound","key","scale","octave","mode","joymode","vlead","spread","clearlow","bass","glide","env","attack","release","voices","stereo","human","strum","arppat","arprate","arplayer","reprate","steprate",
          "swing","quant","bpm","sync","beaton","style","variation","kit","metro","looplen","leadsound","morph","kbd","split","line","reverb","reverbamt","delay","delayamt","chorus","chorusamt","flanger","flangeramt","drive","driveamt","tape","tapeamt","tremolo","tremoloamt",
          "vibrato","filter","cutoff","resonance","lvl1","lvl2","lvl3","lvl4","lvl5","lvl6","mute1","mute2","mute3","mute4","mute5","mute6","mixchords","mixbass","mixlead","mixdrums","vocformant","vocbreath","vocdry" };
template <size_t N> StringArray arr (const char* const (&a)[N]) { StringArray s; for (auto* x : a) s.add (x); return s; }
}

AudioProcessorValueTreeState::ParameterLayout HitchordProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout l; int v = 1;
    auto ch = [&] (const char* id, const char* n, StringArray c, int d) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, v }, n, c, d)); };
    auto bo = [&] (const char* id, const char* n, bool d) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, v }, n, d)); };
    auto pc = [&] (const char* id, const char* n, float d) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, v }, n, NormalisableRange<float> (0, 1), d, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x * 100)) + " %"; }).withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; }))); };
    StringArray snd, lsnd { "Same" }, keys, octs, lens { "Free" }; for (auto& p : hc::patches()) { snd.add (p.name); lsnd.add (p.name); }
    for (int i = 0; i < 12; ++i) keys.add (i == 1 ? "Db" : i == 3 ? "Eb" : i == 6 ? "F#" : i == 8 ? "Ab" : i == 10 ? "Bb" : hc::noteName (i, false));
    for (int i = -2; i <= 2; ++i) octs.add (i > 0 ? "+" + String (i) : String (i)); for (int i = 1; i <= 8; ++i) lens.add (String (i) + (i == 1 ? " Bar" : " Bars"));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", v }, "Volume", NormalisableRange<float> (0, 1), 0.75f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return x < 0.005f ? String ("-inf dB") : String (Decibels::gainToDecibels (x * x * 1.78f), 1) + " dB"; })));
    ch ("sound", "Sound", snd, 3); ch ("key", "Key", keys, 0); ch ("scale", "Scale", arr (hc::scaleNames), 0); ch ("octave", "Octave", octs, 2); ch ("mode", "Mode", arr (hc::modeNames), 0);
    ch ("joymode", "Joystick", arr (hc::joyNames), 0); bo ("vlead", "Voice Leading", false); ch ("spread", "Voicing", { "Close","Open","Wide" }, 0); bo ("clearlow", "Clear Lows", false); ch ("bass", "Bass", { "Off","Root","Slash" }, 0);
    ch ("glide", "Glide", { "Off","Short","Medium","Long" }, 0); ch ("env", "Envelope", arr (hc::envNames), 0);
    auto tm = [&] (const char* id, const char* n, float a, float b) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, v }, n, NormalisableRange<float> (0, 1), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([a, b] (float x, int) { if (x <= 0) return String ("Auto"); const float s = a * std::pow (b, x); return s < 1 ? String (roundToInt (s * 1000)) + " ms" : String (s, 1) + " s"; }))); };
    tm ("attack", "Attack", 0.0005f, 10000.0f); tm ("release", "Release", 0.01f, 500.0f);
    ch ("voices", "Chord Notes", { "All","4","2","1" }, 0); bo ("stereo", "Stereo", true); pc ("human", "Humanize", 0.15f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "strum", v }, "Strum Speed", NormalisableRange<float> (10, 400, 1, 0.5f), 80.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x)) + " ms"; })));
    ch ("arppat", "Arp Pattern", arr (hc::arpNames), 0); ch ("arprate", "Arp Rate", arr (hc::rate2Names), 3); ch ("arplayer", "Arp Layer", { "Arp Only","Chord + Arp","Pulse + Arp" }, 0); ch ("reprate", "Repeat Rate", arr (hc::rate2Names), 3); ch ("steprate", "Step Rate", arr (hc::rate2Names), 2);
    pc ("swing", "Swing", 0); ch ("quant", "Chord Quantize", arr (hc::quantNames), 0);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bpm", v }, "Tempo", NormalisableRange<float> (40, 300, 0.1f, 0.6f), 92.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (x, 1).replace (".0", "") + " BPM"; })));
    ch ("sync", "Sync", { "Internal","Host" }, 1); bo ("beaton", "Beat", false); ch ("style", "Beat Style", arr (hc::styleNames), 0); ch ("variation", "Beat Variation", arr (hc::varNames), 0); ch ("kit", "Drum Kit", arr (hc::kitNames), 0); bo ("metro", "Metronome", false);
    ch ("looplen", "Loop Length", lens, 0); ch ("leadsound", "Lead Sound", lsnd, 0); pc ("morph", "Chord Morph", 1.0f); ch ("kbd", "Keyboard", { "Chords + Lead","Chords","Lead","Chromatic" }, 0);
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "split", v }, "Split", 24, 96, 60, AudioParameterIntAttributes().withStringFromValueFunction ([] (int x, int) { return MidiMessage::getMidiNoteName (x, true, true, 4); })));
    bo ("line", "Line Level", false);
    ch ("reverb", "Reverb", arr (hc::reverbNames), 0); pc ("reverbamt", "Reverb Amount", 0.5f); ch ("delay", "Delay", arr (hc::rateNames), 0); pc ("delayamt", "Delay Amount", 0.4f); ch ("chorus", "Chorus", arr (hc::chorusNames), 0); pc ("chorusamt", "Chorus Amount", 0.5f);
    ch ("flanger", "Flanger", arr (hc::flangerNames), 0); pc ("flangeramt", "Flanger Amount", 0.5f); ch ("drive", "Drive", arr (hc::driveNames), 0); pc ("driveamt", "Drive Amount", 0.5f); ch ("tape", "Tape", arr (hc::tapeNames), 0); pc ("tapeamt", "Tape Amount", 0.5f);
    ch ("tremolo", "Tremolo", arr (hc::rateNames), 0); pc ("tremoloamt", "Tremolo Amount", 0.6f); ch ("vibrato", "Vibrato", arr (hc::lfoNames), 0); bo ("filter", "Filter", false);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "cutoff", v }, "Filter Cutoff", NormalisableRange<float> (0, 1), 1.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { const float f = 20.0f * std::pow (1000.0f, x); return f < 1000 ? String (roundToInt (f)) + " Hz" : String (f / 1000, 1) + " kHz"; })));
    pc ("resonance", "Filter Resonance", 0.2f);
    for (int i = 1; i <= 6; ++i) l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lvl" + String (i), v }, "Track " + String (i) + " Level", NormalisableRange<float> (0, 1), 0.8f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x * 100)) + " %"; })));
    for (int i = 1; i <= 6; ++i) l.add (std::make_unique<AudioParameterBool> (ParameterID { "mute" + String (i), v }, "Track " + String (i) + " Mute", false));
    pc ("mixchords", "Chords Level", 0.8f); pc ("mixbass", "Bass Level", 0.8f); pc ("mixlead", "Lead Level", 0.8f); pc ("mixdrums", "Drums Level", 0.8f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "vocformant", v }, "Vocoder Formant", NormalisableRange<float> (0, 1), 0.5f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { const int s = roundToInt ((x - 0.5f) * 24.0f); return (s > 0 ? "+" : "") + String (s) + " st"; })));
    pc ("vocbreath", "Vocoder Breath", 0.3f); pc ("vocdry", "Vocoder Dry", 0.0f);
    return l;
}

hc::Cfg HitchordProcessor::readCfg (double hostBpm) const
{
    auto f = [this] (int i) { return raw.p[i]->load (std::memory_order_relaxed); }; auto n = [&] (int i) { return (int) (f (i) + 0.5f); }; auto b = [&] (int i) { return f (i) >= 0.5f; };
    hc::Cfg c; c.volume = f (iVolume) * f (iVolume) * 1.78f; c.sound = n (iSound); c.key = n (iKey); c.scale = n (iScale); c.octave = n (iOctave) - 2; c.mode = n (iMode); if (c.mode == hc::mVocoder) { c.mode = hc::mPlay; c.voc = true; } c.vocForm = f (iVocF); c.vocBreath = f (iVocB); c.vocDry = f (iVocD); c.joyMode = n (iJoyMode); c.lead = b (iLead); c.spread = n (iSpread); c.clearLow = b (iClear); c.bass = n (iBass); c.glide = n (iGlide); c.env = n (iEnv);
    c.attack = f (iAttack); c.release = f (iRelease); c.voices = n (iVoices); c.stereo = b (iStereo); c.human = f (iHuman); c.strum = f (iStrum); c.arpPat = n (iArpPat); c.arpRate = n (iArpRate); c.arpLayer = n (iArpLayer); c.repRate = n (iRepRate); c.stepRate = n (iStepRate); c.swing = f (iSwing); c.quant = n (iQuant);
    c.sync = b (iSync); c.bpm = c.sync && hostBpm > 20 ? (float) hostBpm : f (iBpm); c.beatOn = b (iBeatOn); c.style = n (iStyle); c.var = n (iVar); c.kit = n (iKit); c.metro = b (iMetro); c.loopLen = n (iLoopLen); c.leadSound = n (iLeadSound); c.morph = f (iMorph); c.kbd = n (iKbd); c.split = n (iSplit); c.line = b (iLine); c.lfo = n (iLfo);
    auto& x = c.fx; x.rev = n (iRev); x.revA = f (iRevA); x.del = n (iDel); x.delA = f (iDelA); x.cho = n (iCho); x.choA = f (iChoA); x.fla = n (iFla); x.flaA = f (iFlaA); x.drv = n (iDrv); x.drvA = f (iDrvA); x.tap = n (iTap); x.tapA = f (iTapA); x.tre = n (iTre); x.treA = f (iTreA); x.filt = b (iFilt); x.cut = f (iCut); x.res = f (iRes); x.bpm = c.bpm;
    for (int i = 0; i < 6; ++i) { const float l = f (iL1 + i) / 0.8f; c.lvl[i] = l * l; c.mute[i] = b (iM1 + i); } for (int i = 0; i < 4; ++i) { const float l = f (iPChord + i) / 0.8f; c.part[i] = l * l; }
    return c;
}

// ------------------------------------------------------------------------------------------------ presets d'usine
const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Midnight Tines","KEYS","sound=3,reverb=2,reverbamt=0.35,chorus=2,bass=1" },
        { "Boom Bap Keys","HIP-HOP","sound=12,scale=1,key=9,tape=1,tapeamt=0.5,kit=6,style=7,bass=1,bpm=90,reverb=1,reverbamt=0.2,swing=0.1" },
        { "Dusty Soul","HIP-HOP","sound=3,scale=7,key=2,tape=2,tapeamt=0.6,chorus=1,kit=6,style=7,variation=1,bass=1,bpm=86,joymode=1" },
        { "Bristol Fog","TRIP-HOP","sound=5,scale=1,key=0,tape=3,tapeamt=0.6,reverb=5,reverbamt=0.35,kit=6,style=8,bass=2,bpm=82,drive=1,driveamt=0.4" },
        { "Smoked Vibes","TRIP-HOP","sound=14,scale=2,key=4,delay=2,delayamt=0.35,reverb=6,reverbamt=0.4,kit=7,style=8,bpm=78,bass=1" },
        { "Rainy Lo-Fi","LO-FI","sound=2,scale=0,key=5,tape=1,tapeamt=0.7,filter=1,cutoff=0.72,kit=7,style=7,bass=1,bpm=76,swing=0.15,joymode=1" },
        { "Study Nylon","LO-FI","sound=16,mode=1,strum=95,tape=2,tapeamt=0.5,reverb=1,reverbamt=0.3,kit=7,style=7,variation=5,bpm=80,human=0.35" },
        { "Slow Strings","PAD","sound=5,env=3,reverb=2,reverbamt=0.5,spread=1,vlead=1" },
        { "Choir Drone","PAD","sound=13,mode=3,reverb=5,reverbamt=0.5,spread=2,vlead=1" },
        { "Ocean Pad","PAD","sound=27,mode=3,reverb=2,reverbamt=0.6,bass=1" },
        { "Under The Riffs","METAL","sound=5,scale=1,key=7,clearlow=1,spread=1,vlead=1,drive=1,driveamt=0.35,reverb=3,reverbamt=0.4,env=1" },
        { "Doom Organ","METAL","sound=18,scale=2,key=7,bass=1,drive=2,driveamt=0.6,reverb=2,reverbamt=0.45,mode=3" },
        { "Black Choir","METAL","sound=13,scale=2,key=2,clearlow=1,spread=2,tape=3,reverb=5,reverbamt=0.45,env=1" },
        { "Neon Arp","SYNTH","sound=0,mode=4,arppat=2,arprate=4,arplayer=0,delay=3,delayamt=0.4,filter=1,cutoff=0.7,resonance=0.4,bass=1,bpm=110" },
        { "Finger Picker","GUITAR","sound=16,mode=4,arppat=5,arprate=3,bass=1,reverb=1,reverbamt=0.35,human=0.3" },
        { "Campfire Strum","GUITAR","sound=16,mode=1,strum=60,human=0.4,reverb=1,reverbamt=0.25" },
        { "Harp Cascade","GUITAR","sound=17,mode=1,strum=320,reverb=2,reverbamt=0.5,delay=2,delayamt=0.25,spread=2" },
        { "House Stabs","DANCE","sound=26,mode=5,reprate=3,env=4,kit=2,style=4,delay=4,delayamt=0.3,bpm=124,bass=1" },
        { "Trance Gate","DANCE","sound=0,mode=5,reprate=4,reverb=2,reverbamt=0.35,bpm=136,chorus=3" },
        { "Dub Skank","DUB","sound=8,mode=5,reprate=2,env=4,delay=2,delayamt=0.65,reverb=4,reverbamt=0.5,kit=1,style=2,bpm=72" },
        { "Trap Bells","TRAP","sound=15,scale=1,key=1,octave=3,reverb=2,reverbamt=0.4,kit=5,style=9,bass=1,bpm=140" },
        { "Wow Machine","SYNTH","sound=21,flanger=1,delay=2,delayamt=0.3,bass=1" },
        { "Brass Section","BRASS","sound=7,reverb=1,reverbamt=0.35,human=0.25,bass=1" },
        { "Sunday Organ","KEYS","sound=4,vibrato=1,reverb=2,reverbamt=0.3,bass=1,vlead=1" },
        { "Aurora Borealis","AMBIENT","sound=37,reverb=8,reverbamt=0.45,spread=1,vlead=1" },
        { "Velvet Horizon","AMBIENT","sound=38,reverb=5,reverbamt=0.5,bass=1,vlead=1,spread=1" },
        { "Shimmer Cathedral","AMBIENT","sound=45,reverb=7,reverbamt=0.5,spread=1,vlead=1" },
        { "Frozen Lake","AMBIENT","sound=42,reverb=8,reverbamt=0.4,spread=2,vlead=1" },
        { "Felt In The Fog","AMBIENT","sound=43,reverb=5,reverbamt=0.45,delay=1,delayamt=0.2,bass=1,human=0.3" },
        { "Tine Clouds","AMBIENT","sound=44,reverb=7,reverbamt=0.4,chorus=2,chorusamt=0.4,bass=1,joymode=1" },
        { "Halo","AMBIENT","sound=40,mode=3,reverb=8,reverbamt=0.45,spread=2,vlead=1" },
        { "Night Choir","AMBIENT","sound=41,scale=1,key=9,reverb=5,reverbamt=0.5,spread=1,vlead=1" },
        { "Deep Orbit","AMBIENT","sound=47,scale=1,key=2,reverb=8,reverbamt=0.5,bass=1,vlead=1" },
        { "Event Horizon","AMBIENT","sound=48,scale=2,key=4,mode=3,reverb=8,reverbamt=0.5,spread=2,vlead=1" },
        { "Solar Sail","AMBIENT","sound=49,mode=3,reverb=7,reverbamt=0.45,spread=1,vlead=1" },
        { "Tears Of Neon","AMBIENT","sound=50,scale=1,key=2,reverb=8,reverbamt=0.4,delay=2,delayamt=0.2,bass=1,vlead=1" },
        { "Glass Garden","AMBIENT","sound=35,reverb=7,reverbamt=0.45,spread=1,vlead=1" },
        { "Northern Strings","AMBIENT","sound=46,reverb=5,reverbamt=0.45,spread=1,vlead=1" },
        { "Dawn Arpeggio","AMBIENT","sound=51,mode=4,arppat=2,arprate=3,arplayer=1,delay=2,delayamt=0.35,reverb=8,reverbamt=0.4,bpm=84,human=0.2" },
        { "Cassette Memory","AMBIENT","sound=52,tape=3,tapeamt=0.6,reverb=6,reverbamt=0.45,joymode=1,bass=1" },
        { "Concert Hall","KEYS","sound=28,reverb=2,reverbamt=0.3,human=0.2" },
        { "Suitcase Lounge","KEYS","sound=30,chorus=2,chorusamt=0.35,reverb=3,reverbamt=0.25,bass=1,joymode=1" },
        { "Ladder Horizon","ANALOG","sound=53,reverb=5,reverbamt=0.35,bass=1,vlead=1" },
        { "Black Monolith","ANALOG","sound=54,scale=1,key=2,reverb=5,reverbamt=0.35,bass=1,vlead=1" },
        { "Velour Night","ANALOG","sound=55,reverb=8,reverbamt=0.3,chorus=2,chorusamt=0.25,spread=1,vlead=1" },
        { "Titan Rising","ANALOG","sound=56,scale=1,key=9,reverb=8,reverbamt=0.35,bass=1,vlead=1" },
        { "Amber Machine","ANALOG","sound=57,reverb=5,reverbamt=0.35,chorus=3,chorusamt=0.4,spread=1,vlead=1" },
        { "Fat Poly Stab","ANALOG","sound=58,scale=1,key=0,reverb=2,reverbamt=0.2,delay=2,delayamt=0.2,bass=1" },
        { "Sunken Cathedral","ANALOG","sound=60,scale=1,key=2,reverb=8,reverbamt=0.4,bass=1,vlead=1" },
        { "Burnt Horizon","ANALOG","sound=61,reverb=5,reverbamt=0.35,bass=1,vlead=1" },
        { "Molten Sky","ANALOG","sound=62,scale=1,key=4,reverb=8,reverbamt=0.3,bass=1,vlead=1" },
        { "Rust Orchestra","ANALOG","sound=63,scale=1,key=7,reverb=5,reverbamt=0.35,spread=1,vlead=1" },
        { "Furnace Riff","ANALOG","sound=64,scale=1,key=2,reverb=1,reverbamt=0.2,bass=1" },
        { "Torn Velvet Haze","ANALOG","sound=65,reverb=8,reverbamt=0.35,tape=3,tapeamt=0.3,vlead=1,spread=1" },
        { "Doom Procession","ANALOG","sound=66,scale=1,key=0,octave=1,reverb=5,reverbamt=0.35,bass=1,vlead=1" },
        { "Toy Box","KEYS","sound=67,reverb=1,reverbamt=0.25,human=0.3" },
        { "Haunted Nursery","KEYS","sound=67,scale=1,key=9,reverb=7,reverbamt=0.4,delay=2,delayamt=0.25,tape=3,tapeamt=0.4,human=0.4" },
        { "Bar At Closing Time","KEYS","sound=68,scale=1,key=0,reverb=1,reverbamt=0.2,tape=2,tapeamt=0.3,human=0.4,joymode=1" },
        { "Iron Wall","ANALOG","sound=69,scale=1,key=2,reverb=1,reverbamt=0.2,bass=1" },
        { "Reese Ritual","ANALOG","sound=70,scale=1,key=5,reverb=5,reverbamt=0.3,bass=1,vlead=1" },
        { "Torn Signal","ANALOG","sound=71,scale=1,key=9,delay=2,delayamt=0.2,reverb=2,reverbamt=0.25,bass=1" },
        { "Acid Vespers","ANALOG","sound=72,scale=1,key=2,reverb=8,reverbamt=0.3,bass=1,vlead=1" },
        { "Growling Dark","ANALOG","sound=73,scale=1,key=4,reverb=1,reverbamt=0.2,bass=1" },
        { "Magma Fanfare","ANALOG","sound=74,scale=1,key=7,reverb=2,reverbamt=0.3,bass=1" },
        { "Monks On Fire","ANALOG","sound=75,scale=1,key=2,reverb=8,reverbamt=0.35,vlead=1,spread=1" },
        { "Sludge March","ANALOG","sound=76,scale=1,key=0,octave=1,reverb=1,reverbamt=0.15,bass=1" },
        { "Overheated","ANALOG","sound=77,scale=1,key=10,reverb=5,reverbamt=0.3,bass=1,vlead=1" },
        { "Black Sunrise","ANALOG","sound=78,scale=1,key=2,reverb=8,reverbamt=0.35,bass=1,vlead=1" },
        { "Attic Toys","KEYS","sound=79,scale=1,key=9,reverb=1,reverbamt=0.25,human=0.4" },
        { "Winding Down","KEYS","sound=80,mode=4,arppat=2,arprate=3,reverb=7,reverbamt=0.35,bpm=76,human=0.3" },
        { "Crushed Nursery","KEYS","sound=81,scale=1,key=2,reverb=2,reverbamt=0.25,delay=2,delayamt=0.2,human=0.3" },
        { "Doll House","KEYS","sound=82,scale=1,key=0,reverb=8,reverbamt=0.35,tape=3,tapeamt=0.35,human=0.4" },
        { "Init","INIT","sound=0" } };
    return p;
}

// ------------------------------------------------------------------------------------------------ vie du plugin
HitchordProcessor::HitchordProcessor()
    : AudioProcessor (BusesProperties().withInput ("Sample In", AudioChannelSet::stereo(), false).withOutput ("Main", AudioChannelSet::stereo(), true).withOutput ("Chords", AudioChannelSet::stereo(), false)
                          .withOutput ("Bass", AudioChannelSet::stereo(), false).withOutput ("Lead", AudioChannelSet::stereo(), false).withOutput ("Drums", AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "HITCHORD", layout())
{
    for (int i = 0; i < numIds; ++i) { raw.p[i] = apvts.getRawParameterValue (ids[i]); jassert (raw.p[i] != nullptr); }
    applySet (factoryPresets()[0].set);
    startTimerHz (60);
}
HitchordProcessor::~HitchordProcessor() { stopTimer(); }

void HitchordProcessor::prepareToPlay (double sr, int) { chunkMidi.ensureSize (8192); chunkMidiOut.ensureSize (8192); engine.prepare (sr); for (int i : { (int) iSound, (int) iLeadSound }) { const int s = roundToInt (raw.p[i]->load()) - (i == iLeadSound ? 1 : 0); if (isPositiveAndBelow (s, hc::numFactorySounds)) for (auto& y : hc::patches()[(size_t) s].lay) if (y.bank >= 0) engine.banks->want (y.bank); } }
bool HitchordProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != AudioChannelSet::stereo()) return false;
    for (auto& b : l.inputBuses) if (! b.isDisabled() && b != AudioChannelSet::stereo() && b != AudioChannelSet::mono()) return false;
    return true;
}

void HitchordProcessor::processBlock (AudioBuffer<float>& buf, MidiBuffer& midi)
{
    ScopedNoDenormals nd; const int n = buf.getNumSamples(); if (n == 0) return;
    double bpm = 0, ppq = 0; bool playing = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) { bpm = pos->getBpm().orFallback (0); playing = pos->getIsPlaying(); if (auto q = pos->getPpqPosition()) ppq = *q; else playing = false; }
    for (const auto m : midi) if (m.getMessage().isProgramChange()) pendingProgram = m.getMessage().getProgramChangeNumber();
    if (n > maxChunk)                                                       // tres gros blocs (rendu hors ligne) : traites par morceaux
    {
        chunkMidiOut.clear();
        for (int s = 0; s < n; s += maxChunk)
        {
            const int len = jmin (maxChunk, n - s); chunkMidi.clear(); for (const auto m : midi) if (m.samplePosition >= s && m.samplePosition < s + len) chunkMidi.addEvent (m.getMessage(), m.samplePosition - s);
            AudioBuffer<float> part (buf.getArrayOfWritePointers(), buf.getNumChannels(), s, len); processChunk (part, chunkMidi, bpm, playing, ppq + (bpm > 0 ? (double) s / getSampleRate() * bpm / 60.0 : 0.0));
            for (const auto m : chunkMidi) chunkMidiOut.addEvent (m.getMessage(), m.samplePosition + s);
        }
        midi.swapWith (chunkMidiOut); return;
    }
    processChunk (buf, midi, bpm, playing, ppq);
}

void HitchordProcessor::processChunk (AudioBuffer<float>& buf, MidiBuffer& midi, double bpm, bool playing, double ppq)
{
    const int n = buf.getNumSamples(); const float* side = nullptr; float* sideBuf = sideMem.data();
    if (getBusCount (true) > 0 && getBus (true, 0)->isEnabled())
    {
        auto in = getBusBuffer (buf, true, 0); const int c = in.getNumChannels();
        if (c > 0) { for (int i = 0; i < n; ++i) { float x = 0; for (int k = 0; k < c; ++k) x += in.getReadPointer (k)[i]; sideBuf[i] = x / (float) c; } side = sideBuf; }
    }
    sideOn = side != nullptr; buf.clear();
    float* out[5][2] {};
    for (int i = 0; i < jmin (5, getBusCount (false)); ++i) if (getBus (false, i)->isEnabled()) { auto o = getBusBuffer (buf, false, i); if (o.getNumChannels() > 1) { out[i][0] = o.getWritePointer (0); out[i][1] = o.getWritePointer (1); } }
    if (out[0][0] == nullptr) return;
    engine.djMorph = djMorph.load(); engine.offline = isNonRealtime();
    MidiBuffer mo; engine.process (out, n, side, midi, mo, readCfg (bpm), playing, ppq); midi.swapWith (mo);
}

AudioProcessorEditor* HitchordProcessor::createEditor() { return new HitchordEditor (*this); }

void HitchordProcessor::timerCallback()
{
    if (const int p = pendingProgram.exchange (-1); p >= 0 && p < getNumPrograms()) loadFactory (p);
    auto& prm = getParameters();
    for (int c = 0; c < 128; ++c) if (engine.ccParamNew[c].exchange (false))
    {
        const int i = engine.learnCC[c].load() - hc::tgParam;
        if (isPositiveAndBelow (i, prm.size())) { auto* q = prm[i]; const float v = engine.ccParam[c].load(); if (std::abs (q->getValue() - v) > 1e-5f) q->setValueNotifyingHost (v); }
    }
    if (const int t = engine.noteParamTg.exchange (0); t >= hc::tgParam && isPositiveAndBelow (t - hc::tgParam, prm.size()))      // une note fait avancer un choix ou bascule un interrupteur
    { auto* q = prm[t - hc::tgParam]; const int st = q->getNumSteps(); float v = st > 1 && st < 200 ? q->getValue() + 1.0f / (float) (st - 1) : q->getValue() > 0.5f ? 0.0f : 1.0f; if (v > 1.001f) v = 0; q->setValueNotifyingHost (v); }
    if (learnTarget > 0) if (const int g = engine.learnGot.exchange (-1); g >= 0)
    {
        const int t = learnTarget; forget (t); if (g < 128) engine.learnCC[g] = t; else engine.learnNote[g - 128] = t;
        learnTarget = 0; engine.learnArmed = false;
    }
    if (++morphChecked % 20 == 0) { bool m = false; const int t = hc::tgParam + apvts.getParameter ("morph")->getParameterIndex(); for (auto& c : engine.learnCC) m |= c.load() == t; djMorph = m; }
    for (int i = 0; i < 6; ++i)
    {
        if (engine.pubReady[i].load (std::memory_order_acquire)) { tracks[i] = engine.pub[i]; engine.pubReady[i].store (false, std::memory_order_release); }
        if (auto* o = engine.trackOld[i].exchange (nullptr)) delete o;
    }
    if (auto* s = engine.sampleOld.exchange (nullptr)) delete s;
    if (engine.sampleState.load() == 2) analyseSample();
    if (++undoDiv >= 6) { undoDiv = 0; undoTick(); }
}

// sample enregistre : silences coupes, hauteur detectee (autocorrelation), niveau normalise
void HitchordProcessor::analyseSample()
{
    auto s = std::make_unique<hc::Sample>(); const int n = engine.sampleN.load(); s->rate = engine.sampleRate; s->data.assign (engine.sampleBuf.begin(), engine.sampleBuf.begin() + n); engine.sampleState = 0;
    float pk = 0; for (float x : s->data) pk = jmax (pk, std::abs (x)); if (pk < 0.003f || n < 2000) return;
    int e = n; while (e > 2000 && std::abs (s->data[(size_t) e - 1]) < pk * 0.015f) --e; s->data.resize ((size_t) e);
    for (auto& x : s->data) x *= 0.45f / pk; for (int i = 0; i < jmin (400, e); ++i) { s->data[(size_t) (e - 1 - i)] *= (float) i / 400.0f; if (i < 60) s->data[(size_t) i] *= (float) i / 60.0f; }
    const int st = jmin (e / 5, (int) (s->rate * 0.2)), w = jmin (e - st, (int) (s->rate * 0.12)), lo = (int) (s->rate / 1000), hi = jmin (w / 2, (int) (s->rate / 55)); double best = 0; std::vector<double> ac ((size_t) hi + 2, 0.0);
    for (int l = lo; l <= hi; ++l) { double a = 0, b = 0, c = 0; for (int i = 0; i < w - l; i += 2) { const double x = s->data[(size_t) (st + i)], y = s->data[(size_t) (st + i + l)]; a += x * y; b += x * x; c += y * y; } ac[(size_t) l] = a / (std::sqrt (b * c) + 1e-9); best = jmax (best, ac[(size_t) l]); }
    if (best > 0.5) for (int l = lo + 1; l < hi; ++l) if (ac[(size_t) l] > best * 0.92 && ac[(size_t) l] >= ac[(size_t) l - 1] && ac[(size_t) l] >= ac[(size_t) l + 1]) { const double y0 = ac[(size_t) l - 1], y1 = ac[(size_t) l], y2 = ac[(size_t) l + 1], d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-12); s->root = 69.0f + 12.0f * (float) std::log2 (s->rate / (l + d) / 440.0); break; }
    sampleView = std::make_shared<hc::Sample> (*s); delete engine.sampleIn.exchange (s.release());
}

// ------------------------------------------------------------------------------------------------ presets
void HitchordProcessor::applySet (const String& set)
{
    // chaque reglage va directement a sa valeur finale (jamais par le defaut) ; mixage, volume, tempo hote et MIDI ne bougent pas
    StringPairArray kv; for (auto& t : StringArray::fromTokens (set, ",", "")) kv.set (t.upToFirstOccurrenceOf ("=", false, false), t.fromFirstOccurrenceOf ("=", false, false));
    static const StringArray keep { "volume","line","sync","kbd","split","looplen","metro","beaton","morph","lvl1","lvl2","lvl3","lvl4","lvl5","lvl6","mute1","mute2","mute3","mute4","mute5","mute6","mixchords","mixbass","mixlead","mixdrums" };
    for (auto* q : getParameters()) if (auto* r = dynamic_cast<RangedAudioParameter*> (q))
    { const auto& id = r->paramID; if (keep.contains (id)) continue; const float v = kv.containsKey (id) ? r->convertTo0to1 (kv[id].getFloatValue()) : id == "sound" ? 0.0f : r->getDefaultValue(); if (std::abs (r->getValue() - v) > 1e-6f) r->setValueNotifyingHost (v); }
}
void HitchordProcessor::loadFactory (int i) { if (! isPositiveAndBelow (i, getNumPrograms())) return; applySet (factoryPresets()[(size_t) i].set); presetIdx = i; presetName = factoryPresets()[(size_t) i].name; ++presetSerial; }
void HitchordProcessor::stepPreset (int d) { const int n = getNumPrograms(); loadFactory (presetIdx < 0 ? (d > 0 ? 0 : n - 1) : (presetIdx + d + n) % n); }
File HitchordProcessor::userFolder() { return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile (nhd::folderName()).getChildFile ("Hitchord"); }
bool HitchordProcessor::savePreset (const File& f)
{
    XmlElement x ("HitchordPreset"); for (auto* q : getParameters()) if (auto* r = dynamic_cast<RangedAudioParameter*> (q)) x.setAttribute (r->paramID, r->convertFrom0to1 (r->getValue()));
    ValueTree d = dataTree(); for (int i = 0; i < 6; ++i) d.removeProperty ("t" + String (i), nullptr); x.addChildElement (d.createXml().release());
    f.getParentDirectory().createDirectory(); if (! x.writeTo (f)) return false; presetName = f.getFileNameWithoutExtension(); presetIdx = -1; ++presetSerial; return true;
}
bool HitchordProcessor::loadPreset (const File& f)
{
    auto x = XmlDocument::parse (f); if (x == nullptr || ! x->hasTagName ("HitchordPreset")) return false;
    for (auto* q : getParameters()) if (auto* r = dynamic_cast<RangedAudioParameter*> (q)) if (x->hasAttribute (r->paramID)) r->setValueNotifyingHost (r->convertTo0to1 ((float) x->getDoubleAttribute (r->paramID)));
    if (auto* d = x->getChildByName ("DATA")) { auto t = ValueTree::fromXml (*d); for (auto* k : { "cc", "note" }) t.removeProperty (k, nullptr); restoreData (t); }
    presetName = f.getFileNameWithoutExtension(); presetIdx = -1; ++presetSerial; return true;
}

// ------------------------------------------------------------------------------------------------ annuler / retablir
std::vector<float> HitchordProcessor::paramsNow() const { std::vector<float> v; for (auto* q : getParameters()) v.push_back (q->getValue()); return v; }
void HitchordProcessor::applyParams (const std::vector<float>& v)
{
    auto& ps = getParameters(); for (int i = 0; i < jmin ((int) v.size(), ps.size()); ++i) if (std::abs (ps[i]->getValue() - v[(size_t) i]) > 1e-6f) { ps[i]->beginChangeGesture(); ps[i]->setValueNotifyingHost (v[(size_t) i]); ps[i]->endChangeGesture(); }
    undoBase = v; undoLast = v; uiTouched = false;
}
void HitchordProcessor::undoTick()
{
    auto now = paramsNow(); if (undoBase.size() != now.size()) { undoBase = now; undoLast = now; return; }
    bool diff = false; for (size_t i = 0; i < now.size() && ! diff; ++i) diff = std::abs (now[i] - undoBase[i]) > 1e-6f;
    if (! diff) { uiTouched = false; return; }
    const uint32 t = Time::getMillisecondCounter(); if (undoLast != now) { undoLast = now; undoChanged = t; return; }
    if (t - undoChanged < 500) return;
    if (uiTouched.exchange (false)) { undoList.push_back (undoBase); if (undoList.size() > 64) undoList.erase (undoList.begin()); redoList.clear(); }
    undoBase = now;                                                         // automation ou hote : suivi sans entree d'annulation
}
bool HitchordProcessor::undo() { undoChanged = 0; undoTick(); if (undoList.empty()) return false; redoList.push_back (paramsNow()); auto v = undoList.back(); undoList.pop_back(); applyParams (v); return true; }
bool HitchordProcessor::redo() { if (redoList.empty()) return false; undoList.push_back (paramsNow()); auto v = redoList.back(); redoList.pop_back(); applyParams (v); return true; }

// effets au hasard, dans des reglages qui restent musicaux
void HitchordProcessor::randomFx()
{
    Random r; auto set = [this] (const char* id, float plain) { auto* q = apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (plain)); q->endChangeGesture(); };
    auto pick = [&] (const char* id, const char* amt, float chance, int n, float lo, float hi) { set (id, r.nextFloat() < chance ? (float) (1 + r.nextInt (n - 1)) : 0.0f); if (amt) set (amt, lo + (hi - lo) * r.nextFloat()); };
    pick ("reverb", "reverbamt", 0.8f, 9, 0.2f, 0.55f); pick ("delay", "delayamt", 0.4f, 6, 0.15f, 0.45f); pick ("chorus", "chorusamt", 0.4f, 5, 0.25f, 0.6f); pick ("flanger", "flangeramt", 0.15f, 5, 0.2f, 0.5f);
    pick ("drive", "driveamt", 0.25f, 5, 0.15f, 0.5f); pick ("tape", "tapeamt", 0.35f, 4, 0.2f, 0.6f); pick ("tremolo", "tremoloamt", 0.12f, 6, 0.3f, 0.7f);
    const bool f = r.nextFloat() < 0.25f; set ("filter", f ? 1.0f : 0.0f); if (f) { set ("cutoff", 0.5f + 0.4f * r.nextFloat()); set ("resonance", 0.1f + 0.4f * r.nextFloat()); }
    uiTouched = true;
}

// ------------------------------------------------------------------------------------------------ MIDI Learn
void HitchordProcessor::learn (int t) { learnTarget = t; engine.learnGot = -1; engine.learnArmed = t > 0; }
void HitchordProcessor::forget (int t) { for (auto& c : engine.learnCC) if (c.load() == t) c = 0; for (auto& c : engine.learnNote) if (c.load() == t) c = 0; }
void HitchordProcessor::forgetAll() { for (auto& c : engine.learnCC) c = 0; for (auto& c : engine.learnNote) c = 0; }
String HitchordProcessor::mappingText (int t) const
{
    for (int i = 0; i < 128; ++i) { if (engine.learnCC[i].load() == t) return "CC " + String (i); if (engine.learnNote[i].load() == t) return "Note " + MidiMessage::getMidiNoteName (i, true, true, 4); }
    return {};
}

// ------------------------------------------------------------------------------------------------ etat du projet
ValueTree HitchordProcessor::dataTree() const
{
    ValueTree d ("DATA"); d.setProperty ("v", 2, nullptr); String s, k, c, n; for (auto& x : engine.seq) s << String (x.load()) << " "; for (int i = 0; i < 7; ++i) k << engine.keyOct[i].load() << " " << engine.keyInv[i].load() << " " << engine.keyLock[i].load() << " ";
    for (int i = 0; i < 128; ++i) { if (const int v = engine.learnCC[i].load()) c << i << ":" << (v >= hc::tgParam ? dynamic_cast<AudioProcessorParameterWithID*> (getParameters()[v - hc::tgParam])->paramID : "#" + String (v)) << " "; if (const int v = engine.learnNote[i].load()) n << i << ":" << (v >= hc::tgParam ? dynamic_cast<AudioProcessorParameterWithID*> (getParameters()[v - hc::tgParam])->paramID : "#" + String (v)) << " "; }
    d.setProperty ("seq", s.trim(), nullptr); d.setProperty ("seqlen", engine.seqLen.load(), nullptr); d.setProperty ("keys", k.trim(), nullptr); d.setProperty ("cc", c.trim(), nullptr); d.setProperty ("note", n.trim(), nullptr);
    if (const auto v = sampleView)                                          // sample enregistre : 16 bits
    {
        MemoryOutputStream o; o.writeDouble (v->rate); o.writeFloat (v->root); for (float x : v->data) o.writeShort ((short) roundToInt (jlimit (-1.0f, 1.0f, x) * 32767.0f)); d.setProperty ("sample", Base64::toBase64 (o.getData(), o.getDataSize()), nullptr);
    }
    for (int i = 0; i < 6; ++i)
    {
        const auto& t = tracks[i]; if (t.ev.empty()) continue; MemoryOutputStream o;
        o.writeFloat (t.len); o.writeInt (t.key); o.writeInt (t.sound); o.writeInt (t.kit); o.writeInt (t.part); o.writeInt ((int) t.ev.size()); for (auto& e : t.ev) { o.writeFloat (e.t); o.writeByte ((char) e.type); o.writeByte ((char) e.part); o.writeByte ((char) e.note); o.writeByte ((char) e.vel); }
        d.setProperty ("t" + String (i), Base64::toBase64 (o.getData(), o.getDataSize()), nullptr);
    }
    return d;
}
void HitchordProcessor::restoreData (const ValueTree& d)
{
    if (d.hasProperty ("seq")) { auto a = StringArray::fromTokens (d["seq"].toString(), " ", ""); for (int i = 0; i < 16; ++i) engine.seq[i] = (uint32_t) a[i].getIntValue(); engine.seqLen = jlimit (1, 16, (int) d["seqlen"]); }
    if (d.hasProperty ("keys")) { auto a = StringArray::fromTokens (d["keys"].toString(), " ", ""); for (int i = 0; i < 7; ++i) { engine.keyOct[i] = jlimit (-2, 2, a[i * 3].getIntValue()); engine.keyInv[i] = jlimit (0, 3, a[i * 3 + 1].getIntValue()); engine.keyLock[i] = jlimit (0, 10, a[i * 3 + 2].getIntValue()); } }
    auto maps = [&] (const char* id, std::atomic<int>* m)
    {
        if (! d.hasProperty (id)) return; for (int i = 0; i < 128; ++i) m[i] = 0;
        for (auto& t : StringArray::fromTokens (d[id].toString(), " ", "")) { const int i = t.upToFirstOccurrenceOf (":", false, false).getIntValue(); const auto v = t.fromFirstOccurrenceOf (":", false, false); if (v.isEmpty() || ! isPositiveAndBelow (i, 128)) continue; if (v[0] == '#') m[i] = v.substring (1).getIntValue(); else if (auto* q = apvts.getParameter (v)) m[i] = hc::tgParam + q->getParameterIndex(); }
    };
    if (d.hasProperty ("sample"))
    {
        MemoryOutputStream o; if (Base64::convertFromBase64 (o, d["sample"].toString()) && o.getDataSize() > 64)
        {
            MemoryInputStream in (o.getData(), o.getDataSize(), false); auto s = std::make_unique<hc::Sample>(); s->rate = jlimit (8000.0, 400000.0, in.readDouble()); s->root = jlimit (0.0f, 127.0f, in.readFloat());
            const int n = jmin (2000000, (int) (in.getNumBytesRemaining() / 2)); s->data.reserve ((size_t) n); for (int i = 0; i < n; ++i) s->data.push_back ((float) in.readShort() / 32767.0f); sampleView = std::make_shared<hc::Sample> (*s); delete engine.sampleIn.exchange (s.release());
        }
    }
    maps ("cc", engine.learnCC); maps ("note", engine.learnNote);
    for (int i = 0; i < 6; ++i)
    {
        auto t = std::make_unique<hc::TrackData>(); t->ev.reserve (4096);
        if (d.hasProperty ("t" + String (i)))
        {
            MemoryOutputStream o; if (Base64::convertFromBase64 (o, d["t" + String (i)].toString()) && o.getDataSize() >= 24)
            { MemoryInputStream in (o.getData(), o.getDataSize(), false); t->len = jlimit (0.0f, 4096.0f, in.readFloat()); t->key = jlimit (0, 11, in.readInt()); { const int sd = in.readInt(); t->sound = sd >= hc::sampleSound || (sd == 28 && (int) d.getProperty ("v", 1) < 2) ? (int) hc::sampleSound : jlimit (0, hc::numFactorySounds - 1, sd); } t->kit = jlimit (0, hc::numKits - 1, in.readInt()); t->part = jlimit (0, 3, in.readInt()); const int c = jlimit (0, 4000, in.readInt()); for (int k = 0; k < c && ! in.isExhausted(); ++k) { hc::Ev e; e.t = in.readFloat(); e.type = (uint8_t) jlimit (0, 2, (int) in.readByte()); e.part = (uint8_t) jlimit (0, 3, (int) in.readByte()); e.note = (uint8_t) (in.readByte() & 127); e.vel = (uint8_t) (in.readByte() & 127); t->ev.push_back (e); } }
        }
        else if (! d.hasProperty ("tracks")) { if (tracks[i].ev.empty()) continue; }
        tracks[i] = *t; delete engine.trackIn[i].exchange (t.release());
    }
}
void HitchordProcessor::getStateInformation (MemoryBlock& mb)
{
    auto s = apvts.copyState(); for (auto* k : { "DATA", "UI" }) if (auto c = s.getChildWithName (k); c.isValid()) s.removeChild (c, nullptr);
    auto d = dataTree(); d.setProperty ("tracks", 1, nullptr); s.appendChild (d, nullptr); s.appendChild (uiState.createCopy(), nullptr); s.setProperty ("preset", presetName, nullptr); s.setProperty ("presetIdx", presetIdx, nullptr);
    if (auto x = s.createXml()) { ownSize.save (*x); copyXmlToBinary (*x, mb); }
}
void HitchordProcessor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size);
    if (x != nullptr) ownSize.load (*x); if (x == nullptr) return; auto s = ValueTree::fromXml (*x); if (! s.hasType (apvts.state.getType())) return;
    auto d = s.getChildWithName ("DATA").createCopy(), u = s.getChildWithName ("UI").createCopy(); presetName = s.getProperty ("preset", presetName).toString(); presetIdx = s.getProperty ("presetIdx", 0); programInit = true;
    for (auto* k : { "DATA", "UI" }) if (auto c = s.getChildWithName (k); c.isValid()) s.removeChild (c, nullptr);
    apvts.replaceState (s);
    for (auto c : s) if (c.hasType ("PARAM")) if (auto* q = apvts.getParameter (c["id"].toString())) { const float v = q->convertTo0to1 ((float) c["value"]); if (std::abs (q->getValue() - v) > 1e-6f) q->setValueNotifyingHost (v); }      // valeur exacte, meme si l'hote avait laisse une valeur intermediaire
    if (u.isValid()) { u.removeProperty ("uiSize", nullptr); uiState.copyPropertiesFrom (u, nullptr); } if (d.isValid()) restoreData (d); ++presetSerial;
}

// ------------------------------------------------------------------------------------------------ export MIDI (glisser vers le DAW)
namespace
{
constexpr int tpq = 960;
bool writeFile (const File& f, const std::vector<std::pair<double, hc::Ev>>& ev, double bpm)
{
    MidiFile mf; mf.setTicksPerQuarterNote (tpq); MidiMessageSequence tempo; tempo.addEvent (MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm))); tempo.addEvent (MidiMessage::timeSignatureMetaEvent (4, 4)); mf.addTrack (tempo);
    static const char* nm[4] = { "Chords", "Bass", "Lead", "Drums" }; static const int chn[4] = { 1, 2, 3, 10 }; bool any = false;
    for (int p = 0; p < 4; ++p)
    {
        MidiMessageSequence s; for (auto& [t, e] : ev)
        {
            if (e.part != p) continue; const double k = jmax (0.0, t) * tpq;
            if (e.type == 2) { const int n = hc::drumGM[jlimit (0, hc::numDrums - 1, (int) e.note)]; s.addEvent (MidiMessage::noteOn (10, n, e.vel), k); s.addEvent (MidiMessage::noteOff (10, n), k + tpq / 8); }
            else s.addEvent (e.type ? MidiMessage::noteOn (chn[p], e.note, e.vel) : MidiMessage::noteOff (chn[p], e.note), k);
        }
        if (s.getNumEvents() == 0) continue; s.sort(); s.updateMatchedPairs(); MidiMessageSequence named; named.addEvent (MidiMessage::textMetaEvent (3, nm[p])); named.addSequence (s, 0); named.updateMatchedPairs(); mf.addTrack (named); any = true;
    }
    if (! any) return false; f.getParentDirectory().createDirectory(); f.deleteFile(); FileOutputStream o (f); return o.openedOk() && mf.writeTo (o, 1);
}
}
bool HitchordProcessor::writeMidi (const File& f, int track) const
{
    double mx = 0; for (int i = 0; i < 6; ++i) if (track < 0 || track == i) mx = jmax (mx, (double) tracks[i].len); std::vector<std::pair<double, hc::Ev>> ev; const int key = (int) val ("key");
    for (int i = 0; i < 6; ++i)
    {
        const auto& t = tracks[i]; if ((track >= 0 && track != i) || t.ev.empty() || t.len <= 0) continue; int sh = key - t.key; if (sh > 6) sh -= 12; if (sh < -5) sh += 12;
        for (double o = 0; o < mx - 0.01; o += t.len)
        {
            std::map<int, bool> on; for (auto e : t.ev) { if (e.type != 2) { const int k = e.part << 8 | e.note; if (e.type == 0 && ! on[k]) continue; on[k] = e.type == 1; e.note = (uint8_t) jlimit (0, 127, e.note + sh); } ev.push_back ({ o + e.t, e }); }
            for (auto& [k, v] : on) if (v) ev.push_back ({ o + t.len, hc::Ev { 0, 0, (uint8_t) (k >> 8), (uint8_t) jlimit (0, 127, (k & 255) + sh), 0 } });
        }
    }
    return writeFile (f, ev, engine.disp.bpm.load());
}
bool HitchordProcessor::writeSeqMidi (const File& f) const
{
    std::vector<std::pair<double, hc::Ev>> ev; const double r = hc::rate2Beats ((int) val ("steprate")); hc::Voicing prev;
    for (int i = 0; i < engine.seqLen.load(); ++i)
    {
        const uint32_t s = engine.seq[i].load(); if (! (s & 1)) continue; const int k = (int) (s >> 1 & 7), sc = (int) val ("scale"), jm = (int) val ("joymode");
        auto v = hc::voice (hc::applyJoy (hc::baseChord (sc, k), jm, (int) (s >> 4 & 15), sc), (int) val ("key"), (int) val ("octave") - 2 + engine.keyOct[k].load(), engine.keyInv[k].load(), (int) val ("spread"), val ("vlead") > 0.5f, val ("clearlow") > 0.5f, (int) val ("bass"), jm == hc::jClassic, prev.n ? &prev : nullptr); prev = v;
        auto add = [&] (int n, int p) { ev.push_back ({ i * r, hc::Ev { 0, 1, (uint8_t) p, (uint8_t) n, 104 } }); ev.push_back ({ (i + 1) * r - 0.02, hc::Ev { 0, 0, (uint8_t) p, (uint8_t) n, 0 } }); }; for (int j = 0; j < v.n; ++j) add (v.note[j], hc::pChord); if (v.bass >= 0) add (v.bass, hc::pBass);
    }
    return writeFile (f, ev, engine.disp.bpm.load());
}
bool HitchordProcessor::writeRecentMidi (const File& f) const
{
    const uint32_t e = engine.ringN.load (std::memory_order_acquire), s0 = e > (uint32_t) hc::Engine::ringSize - 64 ? e - (uint32_t) hc::Engine::ringSize + 64 : 0; const double now = engine.monoNow.load(); double first = -1; std::vector<std::pair<double, hc::Ev>> ev; std::map<int, bool> on;
    for (uint32_t i = s0; i < e; ++i)
    {
        const auto r = engine.ring[i % (uint32_t) hc::Engine::ringSize]; if (now - r.m > 32.0) continue; if (first < 0) { if (r.e.type == 0) continue; first = r.m; } const int k = r.e.part << 8 | r.e.note;
        if (r.e.type == 0) { if (! on[k]) continue; on[k] = false; } else if (r.e.type == 1) on[k] = true; ev.push_back ({ r.m - first, r.e });
    }
    for (auto& [k, v] : on) if (v) ev.push_back ({ now - first, hc::Ev { 0, 0, (uint8_t) (k >> 8), (uint8_t) (k & 255), 0 } });
    return writeFile (f, ev, engine.disp.bpm.load());
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HitchordProcessor(); }
