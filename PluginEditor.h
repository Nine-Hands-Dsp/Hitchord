#pragma once
#include "PluginProcessor.h"
#include "Art.h"
#include "NineHandsWindow.h"

class HitchordEditor : public juce::AudioProcessorEditor, private juce::Timer, public juce::DragAndDropContainer
{
public:
    explicit HitchordEditor (HitchordProcessor&);
    ~HitchordEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaintScreen(); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

    juce::Colour colour (int e) const; void setColour (int e, juce::Colour); void askSaveSkin();
    enum Page { pgHome, pgKey, pgChords, pgSetup, pgSounds, pgFx, pgShape, pgModes, pgPlay, pgBeats, pgMixer, pgLoop, numPages };
    void setPage (int p) { page = p; scroll = 0; rowSel = 0; repaintScreen(); }
    void renderNow() { rebuildArt(); rebuildCache(); timerCallback(); }      // captures hors DAW

private:
    using R = juce::Rectangle<float>; using P = juce::Point<float>;
    void timerCallback() override;
    // image
    void rebuildArt(); void rebuildCache(); void drawPrint (juce::Graphics&, bool pressedLayer); void drawKeysDown (juce::Graphics&); void drawStick (juce::Graphics&); static int stickFrameFor (float x, float y); void drawWheel (juce::Graphics&);
    float k() const { return (float) getHeight() / L::H; }
    P toFace (juce::Point<float> p) const { return p / k(); }
    P toScreen (P f) const { return { (f.x - L::sx) / L::sk, (f.y - L::sy) / L::sk }; }
    juce::Rectangle<int> px (R r) const { return (r * k()).getSmallestIntegerContainer().expanded (1); }
    void ask (juce::Rectangle<int> r); void repaintScreen() { ask (px (L::screen)); }
    juce::Font font (float h, int weight = 1) const { return juce::Font (juce::FontOptions (weight == 2 ? bold : weight == 0 ? light : med).withHeight (h * 1.42f)); }
    void text (juce::Graphics&, const juce::String&, float x, float y, float size, juce::Colour, int weight = 1, int align = 0, float maxW = 0) const;   // align 0 gauche, 1 centre, 2 droite ; y = ligne de base
    // ecran
    struct Row { const char* label; const char* id; const char* amt; };
    const std::vector<Row>& rows (int p) const; void drawScreen (juce::Graphics&); void drawHome (juce::Graphics&); void drawSeq (juce::Graphics&); void drawDrums (juce::Graphics&); void drawSample (juce::Graphics&); void drawRows (juce::Graphics&); int scrollMax() const; void showSound(); void stepSound (int d); void drawSounds (juce::Graphics&); void drawModes (juce::Graphics&); void drawMixer (juce::Graphics&); void drawLoop (juce::Graphics&);
    void drawTabs (juce::Graphics&); void head (juce::Graphics&, const juce::String&, const juce::String&); void button (juce::Graphics&, R, const juce::String&, bool on, bool hot, float size = 40); void drawPill (juce::Graphics&); void dragTile (juce::Graphics&, R, const juce::String&);
    void screenDown (P, const juce::MouseEvent&); void screenDrag (P, const juce::MouseEvent&); int seqCell (P) const; static R cell (int i) { return { 44.0f + (float) (i % 8) * 145.0f, 104.0f + (float) (i / 8) * 170.0f, 135, 158 }; }
    static R modeCell (int i) { return { 44.0f + (float) (i % 4) * 290.0f, 110.0f + (float) (i / 4) * 154.0f, 278, 142 }; } static R mixCol (int i) { return { 44.0f + (float) i * 116.0f, 104, 106, 460 }; } static R bottom (int i, int n) { const float w = (1152.0f - (float) (n - 1) * 12) / (float) n; return { 44.0f + (float) i * (w + 12), 480, w, 88 }; } static R loopRow (int i) { return { 44, 100.0f + (float) i * 61.0f, 1152, 55 }; }
    juce::String chordText (int key, uint32_t step) const;
    // commandes
    juce::RangedAudioParameter* par (const juce::String& id) const { return proc.apvts.getParameter (id); }
    float val (const char* id) const { return proc.val (id); } void setPar (const juce::String& id, float norm); void stepPar (const juce::String& id, int d, bool wrap = true);
    void fnButton (int i); void stickTo (int dir); int dirAt (P f) const; void navigate (int dir); void startMidiDrag (int what); juce::PopupMenu trackSounds (int t) const; void choose (const juce::String& id);
    // menus
    void mainMenu(); void keyMenu (int); void stickMenu(); void wheelMenu(); void learnMenu (int target, const juce::String& name); juce::PopupMenu skinMenu(); bool handleSkin (int); void show (juce::PopupMenu&, std::function<void (int)>, juce::Rectangle<int> bar = {}); void addLearn (juce::PopupMenu&, int target); bool handleLearn (int r, int target);
    void status (const juce::String&, float seconds = 2.5f);
    // skins
    void loadSkinFromState(); void applySkin (const juce::String& id); static juce::File skinFolder(); bool saveSkin (const juce::File&); bool loadSkin (const juce::File&); static juce::String startupSkin(); static void setStartupSkin (const juce::String&);
    void applySize (int idx); int sizeIdx() const { return proc.uiSizeIdx.load(); } juce::Rectangle<int> pillPx() const { return px (R (L::sx + 44 * L::sk, L::sy + 494 * L::sk, 1152 * L::sk, 80 * L::sk)); } void presetMenu(); void useSoftwareRenderer();

    HitchordProcessor& proc; juce::SharedResourcePointer<Art> art; juce::Typeface::Ptr light, med, bold; NineHandsMenu::MenuLnf menuLnf; std::unique_ptr<juce::Drawable> logoW, logoB;
    std::array<juce::Colour, numElements> col; juce::String skinId; juce::Image up, dn, st, wh, cUp, cDn; float cacheScale = 0; int resizeSettle = 0, artSettle = 0, scaleTick = 0;
    int page = pgHome, scroll = 0, soundFam = 0, rowSel = 0, glow = 100, uiKey = -1, uiFn = -1, uiDir = 0, shownDir = 0, navTick = 0, dragMode = 0, dragRow = -1, dragWhat = -1; float stickX = 0, stickY = 0, wheelBlur = 0, dragStart = 0, wheelPos = 0; int stickFrame = 0; bool stickHeld = false, stickMoved = false; P hover, stickPos; juce::String dragId;
    juce::String statusText; juce::uint32 statusUntil = 0; bool edited = false; int lastPresetSerial = -1, lastSerial = -1, lastLearn = 0; std::vector<float> lastVals; uint32_t lastKeys = 0, lastFn = 0; juce::String lastSig;
    NineHandsWindow::HostLock lock; NineHandsWindow::SizeKeeper sizeKeeper; void* lastPeer = nullptr; juce::uint32 askedAt = 0, lastRend = 0; bool pendingPaint = false; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<juce::AlertWindow> nameBox; juce::ComponentBoundsConstrainer limits;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitchordEditor)
};
