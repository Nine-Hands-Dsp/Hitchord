#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

struct FactoryPreset { const char* name; const char* tag; const char* set; };
const std::vector<FactoryPreset>& factoryPresets();

class HitchordProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    HitchordProcessor();
    ~HitchordProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Hitchord"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return juce::jmax (0, presetIdx); }
    void setCurrentProgram (int i) override { if (i != presetIdx || ! programInit) { programInit = true; if (i != 0 || presetIdx >= 0) pendingProgram = i; } }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? factoryPresets()[(size_t) i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::ValueTree uiState { "UI" };                                       // skin, molette, joystick : enregistres avec le projet
    std::atomic<int> uiSizeIdx { -1 };                                      // taille choisie au menu de cette instance (-1 = taille par defaut), pas enregistree avec le projet
    hc::Engine engine;

    // ---- presets
    void loadFactory (int);
    void stepPreset (int);
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    static juce::File userFolder();
    juce::String presetName { "Midnight Tines" }; int presetIdx = 0; std::atomic<int> presetSerial { 0 };

    // ---- MIDI Learn : cible = hc::Target, ou hc::tgParam + index du parametre
    void learn (int target); void forget (int target); void forgetAll(); int learning() const { return learnTarget; }
    juce::String mappingText (int target) const;

    // ---- pistes (copie cote interface) et export MIDI
    hc::TrackData tracks[6];
    bool writeMidi (const juce::File&, int track) const;                    // -1 = toutes les pistes
    bool writeSeqMidi (const juce::File&) const;
    bool writeRecentMidi (const juce::File&) const;                         // 8 dernieres mesures jouees
    std::shared_ptr<const hc::Sample> sampleView;
    void touched() { uiTouched = true; }                                    // l'interface vient de changer quelque chose
    bool undo(); bool redo(); bool canUndo() const { return ! undoList.empty(); } bool canRedo() const { return ! redoList.empty(); }
    void randomFx();                           // forme d'onde affichee
    bool sideActive() const { return sideOn.load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    float val (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

private:
    void timerCallback() override;
    void applySet (const juce::String&);
    juce::ValueTree dataTree() const; void restoreData (const juce::ValueTree&);
    void analyseSample();
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&, double bpm, bool playing, double ppq);
    static constexpr int maxChunk = 4096; std::array<float, maxChunk> sideMem {}; juce::MidiBuffer chunkMidi, chunkMidiOut;
    // annuler / retablir : photos des reglages prises quand l'interface les a changes, au repos depuis 0,5 s
    std::vector<float> paramsNow() const; void applyParams (const std::vector<float>&); void undoTick();
    std::vector<float> undoBase, undoLast; std::vector<std::vector<float>> undoList, redoList; juce::uint32 undoChanged = 0; std::atomic<bool> uiTouched { false }; int undoDiv = 0;
    struct P { std::atomic<float>* p[96] {}; } raw; hc::Cfg readCfg (double hostBpm) const;
    int learnTarget = 0; std::atomic<int> pendingProgram { -1 }; bool programInit = false; std::atomic<bool> sideOn { false }; uint32_t morphChecked = 0;
    std::atomic<bool> djMorph { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitchordProcessor)
};
