#include <algorithm>
#include "PluginEditor.h"
using namespace juce;
namespace
{
const char* const plug = "Hitchord"; constexpr int numSizes = 3; const char* const sizeNames[numSizes] = { "60 %", "75 %", "100 %" }; const int sizeH[numSizes] = { 495, 557, 743 };
int widthFor (int h) { return roundToInt ((float) h * L::W / L::H); }
Colour inkOn (Colour c) { return c.getPerceivedBrightness() > 0.52f ? Colour (0xff14161c) : Colour (0xfff5efe4); }
const Colour cGrey (0xffa39b8c), cTile (0xff1f1c19), cLine (0xff4b463d);
}

// ================================================================================================ construction, taille, rendu
HitchordEditor::HitchordEditor (HitchordProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    light = Typeface::createSystemTypefaceFor (BinaryData::PoppinsLight_ttf, BinaryData::PoppinsLight_ttfSize); med = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize); bold = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    menuLnf.f = { med, med, bold };
    auto svg = [] (const char* d, int n) { auto x = XmlDocument::parse (String::fromUTF8 (d, n)); return x ? Drawable::createFromSVG (*x) : nullptr; };
    logoW = svg (BinaryData::NineHandsLogoWhite_svg, BinaryData::NineHandsLogoWhite_svgSize); logoB = svg (BinaryData::NineHandsLogoBlack_svg, BinaryData::NineHandsLogoBlack_svgSize);
    setOpaque (true); glow = NineHandsGlow::percent (plug);
    if (! proc.uiState.hasProperty ("skin")) { const auto s = startupSkin(); if (s.startsWith ("u:")) loadSkin (skinFolder().getChildFile (s.substring (2) + ".hitchordskin")); else proc.uiState.setProperty ("skin", s, nullptr); }
    loadSkinFromState(); rebuildArt();
    lastVals.resize ((size_t) proc.getParameters().size()); for (size_t i = 0; i < lastVals.size(); ++i) lastVals[i] = proc.getParameters()[(int) i]->getValue(); lastPresetSerial = proc.presetSerial.load();
    const int h = sizeH[NineHandsWindow::openIndex (plug, sizeIdx(), numSizes)];
    limits.setFixedAspectRatio (L::W / L::H); limits.setSizeLimits (widthFor (sizeH[0]), sizeH[0], widthFor (1114), 1114); setConstrainer (&limits); setResizable (true, true); lock.setLimits (widthFor (sizeH[0]), sizeH[0], widthFor (1114), 1114);
    setSize (widthFor (h), h); wheelPos = val ("volume"); startTimerHz (30); setWantsKeyboardFocus (true);
}
HitchordEditor::~HitchordEditor() { PopupMenu::dismissAllActiveMenus(); stopTimer(); if (uiKey >= 0) proc.engine.post (hc::Cmd::keyUp, uiKey); if (proc.learning()) proc.learn (0); setConstrainer (nullptr); }

void HitchordEditor::applySize (int i) { const int h = sizeH[jlimit (0, numSizes - 1, i)]; setSize (widthFor (h), h); lock.enforce(); }
void HitchordEditor::useSoftwareRenderer()
{
   #if JUCE_WINDOWS
    if (auto* p = getPeer()) { const int i = jmax (0, p->getAvailableRenderingEngines().indexOf ("Software Renderer")); if (p->getCurrentRenderingEngine() != i) p->setCurrentRenderingEngine (i); }
   #endif
}
void HitchordEditor::parentHierarchyChanged() { useSoftwareRenderer(); lock.track (*this); }
void HitchordEditor::visibilityChanged() { useSoftwareRenderer(); if (isShowing()) repaint(); }
void HitchordEditor::resized() { resizeSettle = cUp.isValid() ? 4 : 1; }
void HitchordEditor::ask (Rectangle<int> r) { if (! pendingPaint) askedAt = Time::getMillisecondCounter(); pendingPaint = true; repaint (r); }

void HitchordEditor::rebuildArt() { art->tint (col.data(), up, dn, st, wh); cacheScale = 0; resizeSettle = jmax (1, resizeSettle); }
void HitchordEditor::rebuildCache()
{
    const float s = jmax (1.0f, Component::getApproximateScaleFactorForComponent (this)); cacheScale = s; const int w = roundToInt ((float) getWidth() * s), h = roundToInt ((float) getHeight() * s); if (w < 10 || h < 10) return;
    auto shrink = [] (const Image& src, int tw, int th) { Image a = src; while (a.getWidth() > tw * 2) a = a.rescaled (a.getWidth() / 2, a.getHeight() / 2, Graphics::mediumResamplingQuality); return a.rescaled (tw, th, Graphics::highResamplingQuality); };
    cUp = shrink (up, w, h); { Graphics g (cUp); g.addTransform (AffineTransform::scale ((float) h / L::H)); drawPrint (g, false); }
    const float q = (float) h / L::H; cDn = shrink (dn, roundToInt (L::keysBox.getWidth() * q), roundToInt (L::keysBox.getHeight() * q));
    { Graphics g (cDn); g.addTransform (AffineTransform::translation (-L::keysBox.getX(), -L::keysBox.getY()).scaled ((float) cDn.getWidth() / L::keysBox.getWidth(), (float) cDn.getHeight() / L::keysBox.getHeight())); drawPrint (g, true); }
}

void HitchordEditor::text (Graphics& g, const String& s, float x, float y, float size, Colour c, int weight, int align, float maxW) const
{
    auto f = font (size, weight); GlyphArrangement ga; ga.addLineOfText (f, s, 0, 0); auto b = ga.getBoundingBox (0, -1, true); float w = b.getRight(), sc = 1;
    if (maxW > 0 && w > maxW) { sc = maxW / w; w = maxW; }
    Graphics::ScopedSaveState ss (g); g.setColour (c); ga.draw (g, AffineTransform::scale (sc, 1.0f).translated (align == 0 ? x : align == 1 ? x - w * 0.5f : x - w, y));
}

// icones KEY, SOUND et MODE : traces vectoriels releves sur les images fournies (reperes de 1254 px, centre 627)
static void drawIcon (Graphics& g, int i, float cx, float cy, float q, Colour c)
{
    Graphics::ScopedSaveState ss (g); g.addTransform (AffineTransform::translation (-627.0f, i == 0 ? -673.0f : i == 1 ? -650.0f : -657.0f).scaled (q).translated (cx, cy)); g.setColour (c); Path p; p.setUsingNonZeroWinding (false);
    if (i == 0)
    {
        p.addRoundedRectangle (157.0f, 382.0f, 939.0f, 582.0f, 106.0f);
        for (int k = 0; k < 4; ++k) p.addRoundedRectangle (217.0f + 217.7f * (float) k, 440.0f, 167.0f, 465.0f, 46.0f, 46.0f, k == 0, k == 3, true, true);
        g.fillPath (p); Path b; for (int k = 0; k < 3; ++k) b.addRoundedRectangle (355.0f + 217.0f * (float) k, 430.0f, 109.0f, 241.0f, 27.0f, 27.0f, false, false, true, true); g.fillPath (b);
    }
    else if (i == 1)
    {
        static const float h[4] = { 747, 562, 370, 202 }; for (int k = -3; k <= 3; ++k) { const float hh = h[std::abs (k)]; p.addRoundedRectangle (627.0f + 137.0f * (float) k - 47.5f, 650.0f - hh * 0.5f, 95.0f, hh, 47.0f); } g.fillPath (p);
    }
    else
    {
        for (int k = -1; k <= 1; ++k) { const float x = 627.0f + 328.0f * (float) k; p.addRoundedRectangle (x - 143.0f, 513.0f, 286.0f, 288.0f, 82.0f); if (k != 0) p.addRoundedRectangle (x - 103.5f, 552.0f, 207.0f, 210.0f, 45.0f); } g.fillPath (p);
    }
}

// serigraphie : nom, logo, textes des touches et des boutons
void HitchordEditor::drawPrint (Graphics& g, bool pressedLayer)
{
    for (int i = 0; i < 7; ++i) { const auto r = L::key (i); text (g, String (i + 1), r.getX() + 44, r.getBottom() - 44, 66, inkOn (col[eKeys]), 2); }
    static const char* n[3] = { "KEY", "SOUND", "MODE" };
    for (int i = 0; i < 3; ++i) { const auto r = L::fn (i); const auto ink = inkOn (col[(size_t) (eBtnKey + i)]); drawIcon (g, i, r.getCentreX(), r.getY() + 130, 0.22f, ink); text (g, n[i], r.getCentreX(), r.getBottom() - 40, 46, ink, 2, 1); }
    if (pressedLayer) return;
    text (g, "Hitchord", 112, 806, 104, col[eInk], 2);
    if (auto* l = (col[eInk].getPerceivedBrightness() > 0.5f ? logoW : logoB).get()) l->drawWithin (g, { 112, 1688, 500, 48 }, RectanglePlacement::xLeft | RectanglePlacement::yMid, 1.0f);
}

void HitchordEditor::drawKeysDown (Graphics& g)
{
    const uint32_t keys = proc.engine.disp.keys.load() | (uiKey >= 0 ? 1u << uiKey : 0u); const uint32_t fn = (uiFn >= 0 ? 1u << uiFn : 0u); const float gl = (float) glow / 100.0f;
    auto blit = [&] (R r) { Graphics::ScopedSaveState s (g); g.reduceClipRegion (r.expanded (9).toNearestInt()); g.setOpacity (1.0f); g.drawImage (cDn, L::keysBox); };
    for (int i = 0; i < 3; ++i) if (fn >> i & 1) blit (L::fn (i));
    for (int i = 0; i < 7; ++i)
    {
        if (! (keys >> i & 1)) { if (proc.engine.keyLock[i].load() > 0) { const auto r = L::key (i); g.setColour (col[eLed]); g.fillEllipse (r.getRight() - 62, r.getBottom() - 66, 22, 22); } continue; }
        const auto r = L::key (i); blit (r); Path p; p.addRoundedRectangle (r.expanded (3), 50);
        for (int j = 16; j >= 1; --j) { g.setColour (col[eLed].withAlpha (0.034f * gl)); g.strokePath (p, PathStrokeType (8.0f + (float) j * 3.2f)); }
        g.setColour (col[eLed]); g.strokePath (p, PathStrokeType (8.0f));
        if (proc.engine.keyLock[i].load() > 0) g.fillEllipse (r.getRight() - 62, r.getBottom() - 66, 22, 22);
    }
}
// image du stick la plus proche : 0 = centre, puis 4 inclinaisons x 10 directions
int HitchordEditor::stickFrameFor (float x, float y)
{
    const int a = jlimit (0, 4, roundToInt (std::sqrt (x * x + y * y) * 4.0f)); if (a == 0) return 0;
    return 1 + (a - 1) * 10 + (roundToInt (std::atan2 (x, -y) / (MathConstants<float>::pi / 5)) + 10) % 10;
}
void HitchordEditor::drawStick (Graphics& g)
{
    const int jm = (int) val ("joymode"), d = shownDir, f = stickFrame;
    { Graphics::ScopedSaveState s (g); Path c; c.addEllipse (L::jx - L::jr, L::jy - L::jr, L::jr * 2, L::jr * 2); g.reduceClipRegion (c); g.setOpacity (1.0f); g.setImageResamplingQuality (Graphics::highResamplingQuality);
      g.drawImage (st, (int) L::stickBox.getX(), (int) L::stickBox.getY(), 500, 500, (f % 6) * 500, (f / 6) * 500, 500, 500); }
    for (int i = 1; i <= 10; ++i)
    {
        const float a = degreesToRadians (hc::joyAngle (i)), c = std::sin (a), s = -std::cos (a); const bool on = i == d; const auto cl = on ? col[eLed] : col[eInk]; const float x = L::jx + 278 * c, y = L::jy + 278 * s;
        if (on) for (int j = 10; j > 0; --j) { g.setColour (cl.withAlpha (0.045f * (float) glow / 100.0f)); const float q = 11.0f + (float) j * 2.6f; g.fillEllipse (x - q, y - q, q * 2, q * 2); }
        const float q = on ? 11.0f : 8.0f; g.setColour (cl); g.fillEllipse (x - q, y - q, q * 2, q * 2);
        const int al = std::abs (c) < 0.1f ? 1 : c > 0 ? 0 : 2; const float ty = al == 1 ? (s < 0 ? L::jy - 304 : L::jy + 342) : L::jy + 308 * s + 17;
        text (g, hc::joyLabel (jm, i), L::jx + 308 * c, ty, 50, cl, on ? 2 : 1, al, al == 2 ? L::jx - 308 * std::abs (c) - 34 : al == 0 ? 1012 - (L::jx + 308 * c) : 0);
    }
}
void HitchordEditor::drawWheel (Graphics& g)
{
    const int f = (((int) std::floor (wheelPos * 192.0f)) % 16 + 16) % 16;   // 16 phases par cran, 12 crans sur la course ; la 17e image est le flou de mouvement
    { Graphics::ScopedSaveState s (g); Path c; c.addRoundedRectangle (L::wheel.reduced (4), 40); g.reduceClipRegion (c); g.setOpacity (1.0f); g.drawImage (wh, (int) L::wheel.getX(), (int) L::wheel.getY(), 140, 580, f * 140, 0, 140, 580);
        if (wheelBlur > 0.02f) { g.setOpacity (jmin (0.75f, wheelBlur)); g.drawImage (wh, (int) L::wheel.getX(), (int) L::wheel.getY(), 140, 580, 16 * 140, 0, 140, 580); g.setOpacity (1.0f); } }
    static const char* n[4] = { "VOLUME", "CUTOFF", "ATTACK", "RELEASE" }; text (g, n[jlimit (0, 3, (int) proc.uiState.getProperty ("wheel", 0))], L::wheel.getCentreX(), 1626, 40, col[eInk], 1, 1);
}

void HitchordEditor::paint (Graphics& g)
{
    pendingPaint = false; lastRend = Time::getMillisecondCounter(); g.fillAll (Colour (0xff0d0e10));
    const auto clip = g.getClipBounds().toFloat() / k();
    if (cUp.isValid()) { g.setOpacity (1.0f); Path shell; shell.addRoundedRectangle (getLocalBounds().toFloat(), L::corner * k()); Graphics::ScopedSaveState s (g); g.reduceClipRegion (shell); g.drawImage (cUp, getLocalBounds().toFloat()); }
    g.addTransform (AffineTransform::scale (k())); if (! cDn.isValid()) return;
    if (clip.intersects (L::keysBox)) drawKeysDown (g);
    if (clip.intersects (R (80, 900, 940, 780))) drawStick (g);
    if (clip.intersects (L::wheel.expanded (30, 60))) drawWheel (g);
    if (clip.intersects (L::screen)) { Graphics::ScopedSaveState s (g); g.setColour (Colour (0xff040506)); g.fillRoundedRectangle (L::screen, 36); g.reduceClipRegion (L::screen.toNearestInt()); g.addTransform (AffineTransform::scale (L::sk).translated (L::sx, L::sy)); drawScreen (g); }
}

// ================================================================================================ ecran
const std::vector<HitchordEditor::Row>& HitchordEditor::rows (int p) const
{
    static const std::vector<Row> key { { "Key","key",nullptr }, { "Scale","scale",nullptr }, { "Octave","octave",nullptr }, { "Joystick","joymode",nullptr }, { "Bass","bass",nullptr } },
        chords { { "Voicing","spread",nullptr }, { "Voice Leading","vlead",nullptr }, { "Clear Lows","clearlow",nullptr }, { "Chord Notes","voices",nullptr }, { "Chord Quantize","quant",nullptr }, { "Humanize",nullptr,"human" }, { "Glide","glide",nullptr }, { "Chord Morph",nullptr,"morph" } },
        setup { { "Tempo",nullptr,"bpm" }, { "Sync","sync",nullptr }, { "Keyboard","kbd",nullptr }, { "Split",nullptr,"split" }, { "Stereo","stereo",nullptr }, { "Line Level","line",nullptr } },
        fx { { "Reverb","reverb","reverbamt" }, { "Delay","delay","delayamt" }, { "Chorus","chorus","chorusamt" }, { "Flanger","flanger","flangeramt" }, { "Drive","drive","driveamt" }, { "Tape","tape","tapeamt" }, { "Tremolo","tremolo","tremoloamt" }, { "Vibrato","vibrato",nullptr }, { "Filter","filter","cutoff" }, { "Resonance",nullptr,"resonance" }, { "Randomize",nullptr,nullptr } },
        shape { { "Envelope","env",nullptr }, { "Attack",nullptr,"attack" }, { "Release",nullptr,"release" }, { "Lead Sound","leadsound",nullptr } },
        play { { "Strum Speed",nullptr,"strum" }, { "Arp Pattern","arppat",nullptr }, { "Arp Rate","arprate",nullptr }, { "Arp Layer","arplayer",nullptr }, { "Repeat Rate","reprate",nullptr }, { "Step Rate","steprate",nullptr }, { "Swing",nullptr,"swing" }, { "Vocoder Formant",nullptr,"vocformant" }, { "Vocoder Breath",nullptr,"vocbreath" }, { "Vocoder Dry",nullptr,"vocdry" } },
        beats { { "Beat","beaton",nullptr }, { "Style","style",nullptr }, { "Variation","variation",nullptr }, { "Drum Kit","kit",nullptr }, { "Swing",nullptr,"swing" }, { "Metronome","metro",nullptr } }, none;
    switch (p) { case pgKey: return key; case pgChords: return chords; case pgSetup: return setup; case pgFx: return fx; case pgShape: return shape; case pgPlay: return play; case pgBeats: return beats; default: return none; }
}
String HitchordEditor::chordText (int key, uint32_t s) const
{
    const int sc = (int) val ("scale"); char b[32]; hc::chordName (b, sizeof (b), hc::applyJoy (hc::baseChord (sc, (int) (s >> 1 & 7)), (int) val ("joymode"), (int) (s >> 4 & 15), sc), key, hc::usesFlats (key, sc)); return b;
}
void HitchordEditor::head (Graphics& g, const String& l, const String& r) { text (g, l, 44, 66, 44, col[eScreen], 2, 0, 620); text (g, r, 1196, 66, 42, cGrey, 1, 2, 520); g.setColour (cLine); g.fillRect (44.0f, 88.0f, 1152.0f, 3.0f); }
void HitchordEditor::button (Graphics& g, R r, const String& t, bool on, bool hot, float size) { g.setColour (on ? col[eLed] : hot ? cTile.brighter (0.22f) : cTile); g.fillRoundedRectangle (r, 14); text (g, t, r.getCentreX(), r.getCentreY() + size * 0.36f, size, on ? inkOn (col[eLed]) : col[eScreen], on ? 2 : 1, 1, r.getWidth() - 16); }
void HitchordEditor::dragTile (Graphics& g, R r, const String& t)
{
    const bool hot = r.contains (hover); g.setColour (hot ? col[eLed].withAlpha (0.22f) : cTile); g.fillRoundedRectangle (r, 14); g.setColour (col[eLed].withAlpha (hot ? 1.0f : 0.6f)); g.drawRoundedRectangle (r.reduced (1.5f), 13, 3);
    for (int i = 0; i < 6; ++i) g.fillEllipse (r.getX() + 18 + (float) (i % 2) * 13, r.getCentreY() - 18 + (float) (i / 2) * 14, 7, 7); text (g, t, r.getCentreX() + 18, r.getCentreY() + 14, 40, col[eScreen], 1, 1, r.getWidth() - 66);
}
void HitchordEditor::drawPill (Graphics& g)                                 // presets et ligne d'etat au meme endroit, jamais les deux
{
    const R r (44, 494, 1152, 80); g.setColour (cTile); g.fillRoundedRectangle (r, 40);
    for (int s : { -1, 1 }) { const float x = s < 0 ? r.getX() + 46 : r.getRight() - 46, y = r.getCentreY(); Path p; p.addTriangle (x + 11.0f * (float) s, y, x - 8.0f * (float) s, y - 15, x - 8.0f * (float) s, y + 15); g.setColour (r.contains (hover) && std::abs (hover.x - x) < 50 ? Colours::white : cGrey); g.fillPath (p); }
    if (statusText.isNotEmpty()) text (g, statusText, r.getCentreX(), r.getCentreY() + 17, 46, col[eLed], 2, 1, 960);        // les fleches restent affichees
    else if ((int) val ("mode") == hc::mVocoder && ! proc.sideActive()) text (g, "ROUTE A VOICE TO THE PLUGIN INPUT", r.getCentreX(), r.getCentreY() + 17, 42, col[eLed], 1, 1, 960);
    else text (g, proc.presetName + (edited ? " *" : ""), r.getCentreX(), r.getCentreY() + 17, 46, col[eScreen], 1, 1, 960);
}

void HitchordEditor::drawScreen (Graphics& g)
{
    if (page == pgHome)
    {
        switch ((int) val ("mode")) { case hc::mSeq: drawSeq (g); break; case hc::mDrums: drawDrums (g); break; case hc::mSample: drawSample (g); break; case hc::mMixer: drawTabs (g); drawMixer (g); break; default: drawHome (g); }
        return;
    }
    drawTabs (g);
    if (page == pgSounds) drawSounds (g); else if (page == pgModes) drawModes (g); else if (page == pgMixer) drawMixer (g); else if (page == pgLoop) drawLoop (g); else drawRows (g);
}
static const std::array<std::vector<std::pair<int, const char*>>, 3>& tabSets()
{
    using E = HitchordEditor; static const std::array<std::vector<std::pair<int, const char*>>, 3> t {{ { { E::pgKey, "KEY" }, { E::pgChords, "CHORDS" }, { E::pgSetup, "SETUP" } }, { { E::pgSounds, "SOUNDS" }, { E::pgFx, "EFFECTS" }, { E::pgShape, "SHAPE" } }, { { E::pgModes, "MODES" }, { E::pgPlay, "PLAY" }, { E::pgBeats, "BEATS" }, { E::pgMixer, "MIX" }, { E::pgLoop, "LOOPER" } } }}; return t;
}
static int groupOf (int page) { const auto& t = tabSets(); for (int i = 0; i < 3; ++i) for (auto& [p, n] : t[(size_t) i]) if (p == page) return i; return -1; }
static float tabX (int n, int i) { return 44.0f + (float) i * (n > 3 ? 208.0f : 300.0f); }

void HitchordEditor::drawTabs (Graphics& g)
{
    const int gr = page == pgHome ? 2 : groupOf (page); if (gr < 0) return; const auto& t = tabSets()[(size_t) gr];
    for (int i = 0; i < (int) t.size(); ++i) { const bool on = t[(size_t) i].first == page || (page == pgHome && t[(size_t) i].first == pgMixer); const float x = tabX ((int) t.size(), i); text (g, t[(size_t) i].second, x, 66, 42, on ? col[eLed] : cGrey, on ? 2 : 1); }
    g.setColour (cLine); g.fillRect (44.0f, 88.0f, 1152.0f, 3.0f); if (page == pgHome) return;
    const bool hot = hover.x > 1110 && hover.y < 88; g.setColour (hot ? Colours::white : cGrey); Path x; x.startNewSubPath (1166, 38); x.lineTo (1192, 64); x.startNewSubPath (1192, 38); x.lineTo (1166, 64); g.strokePath (x, PathStrokeType (6, PathStrokeType::curved, PathStrokeType::rounded));
}
void HitchordEditor::drawHome (Graphics& g)
{
    auto& d = proc.engine.disp; const int key = (int) val ("key"), sc = (int) val ("scale"); const bool fl = hc::usesFlats (key, sc);
    head (g, String (hc::noteName (key, fl)) + " " + hc::scaleNames[sc], String (d.bpm.load(), 1).replace (".0", "") + " BPM");
    const int root = d.root.load(), ty = d.type.load(); static const char* rom[7] = { "I","II","III","IV","V","VI","VII" };
    if (root >= 0)
    {
        const String r = hc::noteName (root, fl), q = ty >= 0 ? hc::typeDef (ty).suffix : ""; text (g, r + q, 40, 228, 150, col[eScreen], 2, 0, 800);
        const int dg = jlimit (0, 6, d.degree.load()); String rn (rom[dg]); if (ty >= 0 && hc::isMinorish (ty)) rn = rn.toLowerCase(); text (g, rn, 1196, 164, 72, col[eLed], 2, 2);
        const int inv = proc.engine.keyInv[dg].load(); static const char* in[4] = { "ROOT","1ST INV","2ND INV","3RD INV" }; text (g, val ("vlead") > 0.5f ? "AUTO LEAD" : in[inv], 1196, 224, 42, cGrey, 1, 2);
    }
    else { text (g, hc::modeNames[(int) val ("mode")], 40, 226, 130, col[eScreen], 2); const bool noIn = (int) val ("mode") == hc::mVocoder && ! proc.sideActive(); text (g, noIn ? "ROUTE A VOICE TO THE INPUT" : "PRESS 1-7", 1196, 224, 42, noIn ? col[eLed] : cGrey, 1, 2, 620); }
    // clavier : do1 a si5
    uint32_t n[4]; for (int i = 0; i < 4; ++i) n[i] = d.notes[i].load(); const float w = 1152.0f / 35.0f; static const int wh_[7] = { 0, 2, 4, 5, 7, 9, 11 }; auto on = [&] (int m) { return d.keys.load() != 0 && (n[m >> 5] >> (m & 31) & 1); };
    for (int i = 0; i < 35; ++i) { const int m = 24 + 12 * (i / 7) + wh_[i % 7]; g.setColour (on (m) ? col[eLed] : Colour (0xffd9d0bf)); g.fillRoundedRectangle (44.0f + (float) i * w, 288, w - 4, 96, 4); }
    for (int i = 0; i < 34; ++i) { const int q = i % 7; if (q == 2 || q == 6) continue; const int m = 25 + 12 * (i / 7) + wh_[q]; g.setColour (Colour (0xff050506)); g.fillRect (44.0f + (float) (i + 1) * w - 14, 286.0f, 24.0f, 62.0f); if (on (m)) { g.setColour (col[eLed]); g.fillRoundedRectangle (44.0f + (float) (i + 1) * w - 11, 288, 18, 57, 3); } }
    // pistes
    for (int i = 0; i < 6; ++i)
    {
        const int s = d.tState[i].load(); const float x = 70.0f + (float) i * 64.0f, y = 438; const auto c = s == hc::tRec || s == hc::tArmed || i == d.sel.load() ? col[eLed] : col[eScreen]; g.setColour (c); Path p;
        if (i < 2) p.addEllipse (x - 16, y - 16, 32, 32); else if (i < 4) p.addRectangle (x - 15, y - 15, 30.0f, 30.0f); else p.addTriangle (x - 18, y + 15, x, y - 17, x + 18, y + 15);
        if (s == hc::tPlay || s == hc::tRec) g.fillPath (p); else g.strokePath (p, PathStrokeType (5));
    }
    const int m = (int) val ("mode");
    text (g, String (hc::patches()[(size_t) (int) val ("sound")].name).toUpperCase() + "   " + String (hc::modeNames[m]).toUpperCase(), 1196, 453, 42, col[eScreen], 1, 2, 720);
    drawPill (g);
}
void HitchordEditor::drawSeq (Graphics& g)
{
    auto& e = proc.engine; const int key = (int) val ("key"), len = e.seqLen.load(), cur = e.seqCursor.load(), st_ = e.disp.step.load(); head (g, "SEQUENCER", String (hc::rate2Names[(int) val ("steprate")]) + "   " + String (len) + " STEPS");
    for (int i = 0; i < 16; ++i)
    {
        const auto r = cell (i); const uint32_t s = e.seq[i].load(); const bool play = e.disp.seqRun.load() && st_ == i, in = i < len; g.setColour (play ? col[eLed] : cTile.withAlpha (in ? 1.0f : 0.45f)); g.fillRoundedRectangle (r, 12);
        if (i == cur && ! e.disp.seqRun.load()) { g.setColour (col[eLed]); g.drawRoundedRectangle (r.reduced (2), 11, 4); }
        const auto c = play ? inkOn (col[eLed]) : col[eScreen]; text (g, String (i + 1), r.getX() + 12, r.getY() + 40, 32, play ? c : cGrey); if (s & 1) text (g, chordText (key, s), r.getCentreX(), r.getY() + 106, 46, c.withMultipliedAlpha (in ? 1.0f : 0.5f), 2, 1, 125);
    }
    static const char* n[6] = { "PLAY", "RATE", "- STEP", "+ STEP", "CLEAR", "MIDI" }; for (int i = 0; i < 5; ++i) button (g, bottom (i, 6), i == 0 && e.disp.seqRun.load() ? "STOP" : n[i], i == 0 && e.disp.seqRun.load(), bottom (i, 6).contains (hover)); dragTile (g, bottom (5, 6), n[5]);
}
void HitchordEditor::drawDrums (Graphics& g)
{
    head (g, "DRUMS", String (hc::kitNames[(int) val ("kit")]).toUpperCase()); const uint32_t keys = proc.engine.disp.keys.load();
    for (int i = 0; i < 7; ++i) { const R r (44.0f + (float) (i % 4) * 290.0f, 108.0f + (float) (i / 4) * 184.0f, 278, 172); const bool on = keys >> i & 1; g.setColour (on ? col[eLed] : cTile); g.fillRoundedRectangle (r, 16); text (g, String (i + 1), r.getX() + 18, r.getY() + 50, 40, on ? inkOn (col[eLed]) : cGrey); text (g, hc::drumNames[i], r.getCentreX(), r.getCentreY() + 38, 56, on ? inkOn (col[eLed]) : col[eScreen], 2, 1); }
    const R k (914, 292, 282, 172); button (g, k, "KIT", false, k.contains (hover), 50); drawPill (g);
}
void HitchordEditor::drawSample (Graphics& g)
{
    auto& e = proc.engine; const int s = e.sampleState.load(); const bool rec = s == 1; const auto v = proc.sampleView; head (g, "SAMPLE", rec ? String ((float) e.sampleN.load() / (float) e.sampleRate, 1) + " s" : v ? "ROOT " + MidiMessage::getMidiNoteName (roundToInt (v->root), true, true, 4) : "EMPTY");
    const R w (44, 108, 1152, 270); g.setColour (cTile); g.fillRoundedRectangle (w, 14); const int n = rec ? e.sampleN.load() : v ? (int) v->data.size() : 0; const float* dt = rec ? e.sampleBuf.data() : v ? v->data.data() : nullptr;
    if (n > 100) { g.setColour (rec ? col[eLed] : col[eScreen]); const int full = rec ? (int) e.sampleBuf.size() : n; for (int i = 0; i < 160; ++i) { const int a = (int) ((int64) full * i / 160), b = (int) ((int64) full * (i + 1) / 160); if (b > n) break; float p = 0; for (int j = a; j < b; j += 4) p = jmax (p, std::abs (dt[j])); const float h = jlimit (3.0f, 250.0f, p * (rec ? 250.0f : 520.0f)); g.fillRect (w.getX() + 12 + (float) i * 7.05f, w.getCentreY() - h * 0.5f, 4.0f, h); } }
    else text (g, proc.sideActive() ? "HIT REC, THEN MAKE A SOUND" : "ROUTE A TRACK TO THE PLUGIN INPUT", w.getCentreX(), w.getCentreY() + 14, 46, cGrey, 1, 1, 1100);
    button (g, { 44, 392, 1152, 84 }, rec ? "STOP" : "REC", rec, R (44, 392, 1152, 84).contains (hover), 46); drawPill (g);
}
void HitchordEditor::drawRows (Graphics& g)
{
    const auto& rs = rows (page); const int n = (int) rs.size(); scroll = jlimit (0, jmax (0, n - 5), scroll);
    for (int v = 0; v < 5 && v + scroll < n; ++v)
    {
        const auto& r = rs[(size_t) (v + scroll)]; const float y = 102.0f + (float) v * 94.0f; const R b (34, y, 1162, 88); const bool sel = v + scroll == rowSel, hot = b.contains (hover); if (hot || sel) { g.setColour (cTile.withAlpha (hot ? 1.0f : 0.6f)); g.fillRoundedRectangle (b, 14); }
        text (g, r.label, 56, y + 61, 50, col[eScreen], sel ? 2 : 1);
        if (r.id == nullptr && r.amt == nullptr) { text (g, "PRESS", 1172, y + 61, 46, cGrey, 1, 2, 260); continue; }
        if (r.id != nullptr) { auto* q = par (r.id); const auto t = q->getCurrentValueAsText(); const bool off = t == "Off"; text (g, t, r.amt ? 820.0f : 1172.0f, y + 61, 50, off ? cGrey : col[eLed], off ? 1 : 2, 2, r.amt ? 390.0f : 640.0f); }
        if (r.amt != nullptr)
        {
            auto* q = par (r.amt); const bool dim = r.id != nullptr && val (r.id) < 0.5f; const R bar (r.id ? 856.0f : 560.0f, y + 33, r.id ? 310.0f : 330.0f, 22); g.setColour (Colour (0xff34302a)); g.fillRoundedRectangle (bar, 11); g.setColour (dim ? cGrey.withAlpha (0.5f) : col[eLed]); g.fillRoundedRectangle (bar.withWidth (jmax (22.0f, bar.getWidth() * q->getValue())), 11);
            if (r.id == nullptr) text (g, q->getCurrentValueAsText(), 1172, y + 61, 46, col[eScreen], 1, 2, 260);
        }
    }
    if (n > 5) { g.setColour (cLine); g.fillRoundedRectangle (1212, 104, 9, 462, 4); g.setColour (cGrey); g.fillRoundedRectangle (1212, 104 + 462.0f * (float) scroll / (float) n, 9, 462.0f * 5.0f / (float) n, 4); }
}
// liste des sons par famille : six onglets, deux colonnes, cinq lignes visibles
static const char* const famNames[6] = { "ALL","KEYS","ANALOG","AMBIENT","SYNTH","OTHER" };
static int famOf (const char* c) { const String s (c); return s == "KEYS" || s == "MALLET" ? 1 : s == "ANALOG" ? 2 : s == "AMBIENT" || s == "PAD" || s == "VOICE" ? 3 : s == "SYNTH" || s == "BASS" ? 4 : 5; }
static const std::vector<int>& soundList (int fam)
{
    static const std::array<std::vector<int>, 6> l = [] { std::array<std::vector<int>, 6> v; for (int f = 1; f < 6; ++f) for (int i = 0; i < hc::numFactorySounds; ++i) if (famOf (hc::patches()[(size_t) i].cat) == f) { v[(size_t) f].push_back (i); v[0].push_back (i); } return v; }();
    return l[(size_t) jlimit (0, 5, fam)];
}
static Rectangle<float> famCell (int i) { static const float w[6] = { 120, 152, 210, 230, 182, 190 }; float x = 34; for (int k = 0; k < i; ++k) x += w[k] + 14; return { x, 100, w[i], 58 }; }
int HitchordEditor::scrollMax() const { return jmax (0, ((int) soundList (soundFam).size() + 1) / 2 - 5); }
void HitchordEditor::showSound()                                           // la ligne du son choisi est visible ; s'il n'est pas dans la famille affichee, retour a ALL
{
    const int cur = (int) val ("sound"); const auto has = [&] (int f) { const auto& l = soundList (f); return (int) (std::find (l.begin(), l.end(), cur) - l.begin()); };
    int p = has (soundFam); if (p >= (int) soundList (soundFam).size()) { soundFam = 0; p = has (0); } const int row = p / 2; if (row < scroll) scroll = row; if (row > scroll + 4) scroll = row - 4; scroll = jlimit (0, scrollMax(), scroll);
}
void HitchordEditor::stepSound (int d) { const auto& l = soundList (soundFam); const int cur = (int) val ("sound"), p = (int) (std::find (l.begin(), l.end(), cur) - l.begin()), n = jlimit (0, (int) l.size() - 1, (p >= (int) l.size() ? 0 : p) + d); setPar ("sound", (float) l[(size_t) n] / (float) (hc::numFactorySounds - 1)); showSound(); }
void HitchordEditor::drawSounds (Graphics& g)
{
    const int cur = (int) val ("sound"); const auto& l = soundList (soundFam); const int rowsN = jmax (5, ((int) l.size() + 1) / 2); scroll = jlimit (0, scrollMax(), scroll);
    for (int i = 0; i < 6; ++i) { const auto c = famCell (i); const bool on = i == soundFam; g.setColour (on ? col[eLed] : c.contains (hover) ? cTile.brighter (0.15f) : cTile); g.fillRoundedRectangle (c, 14); text (g, famNames[i], c.getCentreX(), c.getBottom() - 17, 34, on ? inkOn (col[eLed]) : col[eScreen], 2, 1); }
    for (int i = 0; i < 10; ++i) { const int k = scroll * 2 + i; if (k >= (int) l.size()) break; const int s = l[(size_t) k]; const R r (34.0f + (float) (i % 2) * 584.0f, 176.0f + (float) (i / 2) * 78.0f, 574, 72); const bool on = s == cur, hot = r.contains (hover); if (on || hot) { g.setColour (on ? col[eLed] : cTile); g.fillRoundedRectangle (r, 14); } const auto& p = hc::patches()[(size_t) s]; text (g, p.name, r.getX() + 22, r.getY() + 51, 46, on ? inkOn (col[eLed]) : col[eScreen], on ? 2 : 1, 0, 370); text (g, p.cat, r.getRight() - 18, r.getY() + 49, 34, on ? inkOn (col[eLed]) : cGrey, 1, 2); }
    g.setColour (cLine); g.fillRoundedRectangle (1212, 178, 9, 388, 4); g.setColour (cGrey); g.fillRoundedRectangle (1212, 178 + 388.0f * (float) scroll / (float) rowsN, 9, 388.0f * 5.0f / (float) rowsN, 4);
}
void HitchordEditor::drawModes (Graphics& g) { const int cur = (int) val ("mode"); for (int i = 0; i < hc::numModes; ++i) button (g, modeCell (i), String (hc::modeNames[i]).toUpperCase(), i == cur, modeCell (i).contains (hover), 50); }
void HitchordEditor::drawMixer (Graphics& g)
{
    static const char* id[10] = { "lvl1","lvl2","lvl3","lvl4","lvl5","lvl6","mixchords","mixbass","mixlead","mixdrums" }; static const char* nm[10] = { "1","2","3","4","5","6","CHO","BAS","LEA","DRU" };
    for (int i = 0; i < 10; ++i)
    {
        const auto c = mixCol (i); const bool mute = i < 6 && val (("mute" + String (i + 1)).toRawUTF8()) > 0.5f; const float v = par (id[i])->getValue(); const R bar (c.getX() + 22, c.getY() + 6, c.getWidth() - 44, 376);
        g.setColour (Colour (0xff24211d)); g.fillRoundedRectangle (bar, 14); g.setColour (mute ? cGrey.withAlpha (0.4f) : i < 6 ? col[eLed] : col[eScreen]); g.fillRoundedRectangle (bar.withTrimmedTop (bar.getHeight() * (1 - v)), 14); g.setColour (cGrey); g.fillRect (bar.getX() - 10, bar.getBottom() - bar.getHeight() * 0.8f, 8.0f, 3.0f);
        text (g, mute ? "MUTE" : nm[i], c.getCentreX(), 544, mute ? 32.0f : 42.0f, mute ? col[eLed] : col[eScreen], 2, 1);
    }
}
void HitchordEditor::drawLoop (Graphics& g)
{
    auto& d = proc.engine.disp; const int sel = d.sel.load();
    for (int i = 0; i < 6; ++i)
    {
        const auto r = loopRow (i); const int s = d.tState[i].load(); const bool on = i == sel, mute = val (("mute" + String (i + 1)).toRawUTF8()) > 0.5f; text (g, String (i + 1), r.getX() + 4, r.getY() + 42, 44, on ? col[eLed] : cGrey, on ? 2 : 1);
        const R b (94, r.getY(), 800, r.getHeight()); g.setColour (on ? cTile.brighter (0.12f) : cTile); g.fillRoundedRectangle (b, 10); String lab = "-"; const float len = d.tLen[i].load(), pos = d.tPos[i].load();
        if (s == hc::tPlay) { const uint64_t m = d.tMap[i].load(); g.setColour (mute ? cGrey.withAlpha (0.5f) : col[eScreen]); for (int j = 0; j < 64; ++j) if (m >> j & 1) g.fillRoundedRectangle (b.getX() + 10 + (float) j * 12.2f, b.getY() + 10, 8, b.getHeight() - 20, 3); g.setColour (col[eLed]); g.fillRect (b.getX() + 8 + pos * 782.0f, b.getY(), 5.0f, b.getHeight()); lab = mute ? "MUTE" : proc.tracks[i].part == hc::pDrum ? hc::kitNames[jlimit (0, hc::numKits - 1, proc.tracks[i].kit)] : proc.tracks[i].sound >= 28 ? "Sample" : hc::patches()[(size_t) jlimit (0, 27, proc.tracks[i].sound)].name; }
        if (s == hc::tRec) { g.setColour (col[eLed].withAlpha (0.35f)); g.fillRoundedRectangle (b.withWidth (len > 0 ? jlimit (10.0f, 800.0f, 800.0f * pos / len) : 800.0f), 10); lab = "REC " + String ((int) pos); }
        if (s == hc::tArmed) lab = pos < -0.01f ? "IN " + String ((int) std::ceil (-pos)) : "READY";
        text (g, lab, 1196, r.getY() + 41, 40, s == hc::tRec || s == hc::tArmed ? col[eLed] : s == hc::tEmpty ? cGrey : col[eScreen], s == hc::tRec ? 2 : 1, 2, 286);
    }
    const int s = d.tState[sel].load(); const String t[6] = { s == hc::tRec ? "STOP" : s == hc::tArmed ? "CANCEL" : s == hc::tPlay ? "MUTE" : "REC", d.run.load() ? "PAUSE" : "PLAY", "CAPTURE", par ("looplen")->getCurrentValueAsText().toUpperCase(), "CLEAR", "MIDI" };
    for (int i = 0; i < 5; ++i) button (g, bottom (i, 6), t[i], i == 0 && s == hc::tRec, bottom (i, 6).contains (hover), 38); dragTile (g, bottom (5, 6), t[5]);
}

// ================================================================================================ minuterie
void HitchordEditor::status (const String& s, float sec) { statusText = s; statusUntil = Time::getMillisecondCounter() + (uint32) (sec * 1000); repaintScreen(); }
void HitchordEditor::timerCallback()
{
    sizeKeeper.tick (*this, getHeight(), [this] { return sizeH[NineHandsWindow::openIndex (plug, sizeIdx(), numSizes)]; }, [this] (int h) { setSize (widthFor (h), h); lock.enforce(); });
    const auto now = Time::getMillisecondCounter(); auto& e = proc.engine;
    if (auto* p = getPeer(); p != lastPeer) { lastPeer = p; useSoftwareRenderer(); lock.track (*this); repaint(); }
    if (++scaleTick % 8 == 0) { lock.track (*this); if (std::abs (jmax (1.0f, Component::getApproximateScaleFactorForComponent (this)) - cacheScale) > 0.01f && resizeSettle == 0) resizeSettle = 1; }
    if (pendingPaint && isShowing() && now - askedAt > 1500) { lastPeer = nullptr; useSoftwareRenderer(); askedAt = now; repaint(); }      // chien de garde
    if (artSettle > 0 && --artSettle == 0) rebuildArt();
    if (resizeSettle > 0 && --resizeSettle == 0) { rebuildCache(); repaint(); }

    // reglages modifies : ligne d'etat (jamais lors d'un changement de preset)
    auto& ps = proc.getParameters(); const bool preset = lastPresetSerial != proc.presetSerial.load(); bool any = false;
    for (int i = 0; i < ps.size(); ++i) { const float v = ps[i]->getValue(); if (std::abs (v - lastVals[(size_t) i]) < 1e-5f) continue; lastVals[(size_t) i] = v; any = true; if (! preset) { edited = true; status (ps[i]->getName (40) + "  " + ps[i]->getCurrentValueAsText()); } }
    if (preset) { lastPresetSerial = proc.presetSerial.load(); edited = false; statusText = {}; any = true; loadSkinFromState(); }
    if (statusText.isNotEmpty() && now > statusUntil && proc.learning() == 0) { statusText = {}; repaintScreen(); }
    if (lastLearn != 0 && proc.learning() == 0) { status ("MIDI LEARN  " + proc.mappingText (lastLearn)); } lastLearn = proc.learning();
    if (const int b = e.uiButton.exchange (0); b > 0) fnButton (b - 1);
    if (any) { repaintScreen(); ask (px ({ 60, 900, 960, 780 })); }

    // molette : la position affichee suit le reglage
    static const char* wid[4] = { "volume", "cutoff", "attack", "release" }; const float wv = par (wid[jlimit (0, 3, (int) proc.uiState.getProperty ("wheel", 0))])->getValue(); const float crans = std::abs (wv - wheelPos) * 12.0f, blur = jmax (jlimit (0.0f, 1.0f, (crans - 0.15f) / 0.6f), wheelBlur < 0.02f ? 0.0f : wheelBlur * 0.6f);
    if (std::abs (wv - wheelPos) > 1e-4f || blur != wheelBlur) { wheelPos = wv; wheelBlur = blur; ask (px (L::wheel.expanded (30, 60))); }
    // joystick
    const int ds = uiDir != 0 || stickHeld ? uiDir : e.disp.stick.load(), d = ds; const float an = degreesToRadians (hc::joyAngle (d)), tx = d ? std::sin (an) : 0.0f, ty = d ? -std::cos (an) : 0.0f;
    if (d != shownDir) { shownDir = d; ask (px ({ 60, 900, 960, 780 })); }
    stickX += (tx - stickX) * 0.5f; stickY += (ty - stickY) * 0.5f; if (std::abs (tx - stickX) + std::abs (ty - stickY) < 0.04f) { stickX = tx; stickY = ty; }       // glisse vers sa place, sans saut
    if (const int f = stickFrameFor (stickX, stickY); f != stickFrame) { stickFrame = f; ask (px ({ 60, 900, 960, 780 })); }
    if (stickHeld && uiDir != 0 && page != pgHome && groupOf (page) >= 0 && e.disp.keys.load() == 0 && ++navTick > 10) { navTick = 5; navigate (uiDir); }
    // touches
    uint32_t ks = e.disp.keys.load() | (uiKey >= 0 ? 1u << uiKey : 0); for (int i = 0; i < 7; ++i) if (e.keyLock[i].load()) ks |= 1u << (8 + i); if (ks != lastKeys) { const auto ch = ks ^ lastKeys; lastKeys = ks; for (int i = 0; i < 7; ++i) if (ch >> i & 1 || ch >> (8 + i) & 1) ask (px (L::key (i).expanded (34))); repaintScreen(); }
    const uint32_t fn = uiFn >= 0 ? 1u << uiFn : 0; if (fn != lastFn) { const auto ch = fn ^ lastFn; lastFn = fn; for (int i = 0; i < 3; ++i) if (ch >> i & 1) ask (px (L::fn (i).expanded (20))); }
    // ecran : redessine seulement si ce qu'il montre change
    String sig; sig << (int) proc.sideActive() << e.disp.serial.load() << "|" << (int) e.disp.run.load() << (int) e.disp.seqRun.load() << "|" << e.disp.step.load() << "|" << e.disp.sel.load() << "|" << e.seqCursor.load() << "|" << e.seqLen.load() << "|" << String (e.disp.bpm.load(), 1) << "|" << e.sampleState.load() << "|" << (proc.sampleView ? (int) proc.sampleView->data.size() : 0) << (int) proc.sideActive();
    for (int i = 0; i < 6; ++i) { const int s = e.disp.tState[i].load(); sig << "|" << s; if (page == pgLoop) sig << ":" << roundToInt ((s == hc::tPlay ? 260.0f : 4.0f) * e.disp.tPos[i].load()) << ":" << (int64) e.disp.tMap[i].load() << ":" << proc.tracks[i].sound << ":" << proc.tracks[i].kit; }
    if (e.sampleState.load() == 1) sig << "r" << e.sampleN.load() / 3000; for (auto& s : e.seq) sig << (int) s.load(); if (sig != lastSig) { lastSig = sig; repaintScreen(); }
}

// ================================================================================================ souris
void HitchordEditor::setPar (const String& id, float n) { auto* p = par (id); p->beginChangeGesture(); p->setValueNotifyingHost (jlimit (0.0f, 1.0f, n)); p->endChangeGesture(); }
void HitchordEditor::stepPar (const String& id, int d, bool wrap) { auto* p = par (id); const int n = p->getNumSteps(); if (n < 2 || n > 200) { setPar (id, p->getValue() + (float) d * 0.02f); return; } int i = roundToInt (p->getValue() * (float) (n - 1)) + d; i = wrap ? (i + n) % n : jlimit (0, n - 1, i); setPar (id, (float) i / (float) (n - 1)); }
void HitchordEditor::choose (const String& id)
{
    auto* p = par (id); if (dynamic_cast<AudioParameterBool*> (p) || p->getNumSteps() == 2) { stepPar (id, 1); return; } PopupMenu m; const int n = p->getNumSteps(), c = roundToInt (p->getValue() * (float) (n - 1)); for (int i = 0; i < n; ++i) m.addItem (i + 1, p->getText ((float) i / (float) (n - 1), 64), true, i == c); show (m, [this, id, n] (int r) { if (r > 0) setPar (id, (float) (r - 1) / (float) (n - 1)); });
}
int HitchordEditor::dirAt (P f) const { const float x = f.x - L::jx, y = f.y - L::jy; if (x * x + y * y < 60.0f * 60.0f) return 0; if (stickHeld && page != pgHome && groupOf (page) >= 0 && proc.engine.disp.keys.load() == 0) return 1 + (roundToInt (std::atan2 (x, -y) / (MathConstants<float>::pi / 4)) + 8) % 8; /* menus : huit directions */ return hc::joyDirAt (x, -y, uiDir); }
void HitchordEditor::stickTo (int d) { const bool nav = page != pgHome && groupOf (page) >= 0 && proc.engine.disp.keys.load() == 0 && stickHeld; if (d == uiDir) return; uiDir = d; if (nav) { navTick = 0; if (d) navigate (d); } else proc.engine.joy = d; }
void HitchordEditor::navigate (int d)
{
    if (page == pgSounds) { if (d == 1) stepSound (-2); if (d == 5) stepSound (2); if (d == 3) stepSound (1); if (d == 7) stepSound (-1); return; }
    if (page == pgModes) { if (d == 3 || d == 5) stepPar ("mode", d == 3 ? 1 : 4, true); if (d == 7 || d == 1) stepPar ("mode", d == 7 ? -1 : -4, true); return; }
    const auto& rs = rows (page); const int n = (int) rs.size(); if (n == 0) return; if (d == 1) rowSel = jmax (0, rowSel - 1); if (d == 5) rowSel = jmin (n - 1, rowSel + 1); if (rowSel < scroll) scroll = rowSel; if (rowSel > scroll + 4) scroll = rowSel - 4;
    if (d == 3 || d == 7) { const auto& r = rs[(size_t) rowSel]; if (r.id == nullptr && r.amt == nullptr) { proc.randomFx(); status ("EFFECTS RANDOMIZED"); repaintScreen(); return; } stepPar (r.id ? r.id : r.amt, d == 3 ? 1 : -1, true); } repaintScreen();
}
void HitchordEditor::fnButton (int i)
{
    const uint32_t ks = proc.engine.disp.keys.load();
    if (ks != 0 && (int) val ("mode") != hc::mDrums && ! proc.engine.disp.seqRun.load() && (int) val ("mode") != hc::mDrone)    // accord tenu : renversement, octave - / +
    {
        int kk = 0; while (! (ks >> kk & 1)) ++kk; auto& e = proc.engine; if (i == 0) { e.keyInv[kk] = (e.keyInv[kk].load() + 1) % 3; status ("Chord " + String (kk + 1) + "  Inversion " + String (e.keyInv[kk].load())); } else { e.keyOct[kk] = jlimit (-2, 2, e.keyOct[kk].load() + (i == 1 ? -1 : 1)); status ("Chord " + String (kk + 1) + "  Octave " + String (e.keyOct[kk].load())); } return;
    }
    const auto& t = tabSets()[(size_t) i]; int next = t[0].first; for (size_t j = 0; j < t.size(); ++j) if (t[j].first == page) next = j + 1 < t.size() ? t[j + 1].first : (int) pgHome; setPage (next); if (next == pgSounds) showSound();
}
PopupMenu HitchordEditor::trackSounds (int t) const             // son d'une boucle deja enregistree (500 + son), ou kit pour une piste de batterie
{
    PopupMenu m; const auto& k = proc.tracks[t]; if (k.part == hc::pDrum) { for (int i = 0; i < hc::numKits; ++i) m.addItem (500 + i, hc::kitNames[i], true, k.kit == i); return m; }
    StringArray cats; for (auto& p : hc::patches()) cats.addIfNotAlreadyThere (p.cat); for (auto& c : cats) { PopupMenu s; for (int i = 0; i < hc::numFactorySounds; ++i) if (c == hc::patches()[(size_t) i].cat) s.addItem (500 + i, hc::patches()[(size_t) i].name, true, k.sound == i); m.addSubMenu (c, s); }
    if (proc.sampleView) m.addItem (500 + hc::sampleSound, "Sample", true, k.sound == hc::sampleSound); return m;
}
int HitchordEditor::seqCell (P p) const { for (int i = 0; i < 16; ++i) if (cell (i).contains (p)) return i; return -1; }

bool HitchordEditor::keyPressed (const KeyPress& k)
{
    const bool cmd = k.getModifiers().isCommandDown(); const int c = k.getKeyCode();
    if (cmd && (c == 'Z' || c == 'z') && ! k.getModifiers().isShiftDown()) { status (proc.undo() ? "UNDO" : "NOTHING TO UNDO", 1.2f); return true; }
    if (cmd && ((c == 'Z' || c == 'z') || c == 'Y' || c == 'y')) { status (proc.redo() ? "REDO" : "NOTHING TO REDO", 1.2f); return true; }
    return false;
}
void HitchordEditor::mouseDown (const MouseEvent& e)
{
    proc.touched(); if (! hasKeyboardFocus (true)) grabKeyboardFocus();
    const auto f = toFace (e.position); dragMode = 0; dragWhat = -1; if (proc.learning() && ! e.mods.isPopupMenu()) { proc.learn (0); lastLearn = 0; status ("MIDI LEARN OFF", 1.2f); return; }
    const bool pop = e.mods.isPopupMenu(); const bool onStick = f.getDistanceFrom ({ L::jx, L::jy }) < L::jr + 20;
    for (int i = 0; i < 7; ++i) if (L::key (i).contains (f)) { if (pop) { keyMenu (i); return; } uiKey = i; dragMode = 1; proc.engine.post (hc::Cmd::keyDown, i, jlimit (0.45f, 1.0f, 0.55f + 0.45f * (f.y - L::key (i).getY()) / L::key (i).getHeight())); timerCallback(); return; }
    for (int i = 0; i < 3; ++i) if (L::fn (i).contains (f)) { static const char* n[3] = { "KEY button", "SOUND button", "MODE button" }; if (pop) { learnMenu (hc::tgBtnKey + i, n[i]); return; } uiFn = i; dragMode = 2; fnButton (i); timerCallback(); return; }
    if (onStick) { if (pop) { stickMenu(); return; } stickHeld = true; stickMoved = false; stickPos = f; dragMode = 3; uiDir = proc.engine.joy.load(); if (const int d = dirAt (f); d != 0 && f.getDistanceFrom ({ L::jx, L::jy }) > 120) { stickMoved = true; stickTo (d); } return; }
    if (L::wheel.expanded (20, 10).contains (f)) { if (pop) { wheelMenu(); return; } static const char* wid[4] = { "volume", "cutoff", "attack", "release" }; dragId = wid[jlimit (0, 3, (int) proc.uiState.getProperty ("wheel", 0))]; dragStart = par (dragId)->getValue(); dragMode = 4; par (dragId)->beginChangeGesture(); return; }
    if (L::screen.contains (f)) { screenDown (toScreen (f), e); return; }
    if (pop) mainMenu();
}
void HitchordEditor::screenDown (P p, const MouseEvent& e)
{
    const bool pop = e.mods.isPopupMenu(); auto& eng = proc.engine; const int mode = (int) val ("mode"); const bool home = page == pgHome, mix = page == pgMixer || (home && mode == hc::mMixer);
    if (! home && p.y < 90) { if (p.x > 1110) { setPage (pgHome); return; } const auto& t = tabSets()[(size_t) groupOf (page)]; for (int i = (int) t.size() - 1; i >= 0; --i) if (p.x >= tabX ((int) t.size(), i) - 20) { setPage (t[(size_t) i].first); if (page == pgSounds) showSound(); return; } return; }
    if (mix)
    {
        if (home && p.y < 90) { const auto& t = tabSets()[2]; for (int i = 4; i >= 0; --i) if (p.x >= tabX (5, i) - 20) { setPage (t[(size_t) i].first); return; } }
        static const char* id[10] = { "lvl1","lvl2","lvl3","lvl4","lvl5","lvl6","mixchords","mixbass","mixlead","mixdrums" };
        for (int i = 0; i < 10; ++i) if (mixCol (i).contains (p)) { if (pop) { learnMenu (hc::tgParam + par (id[i])->getParameterIndex(), par (id[i])->getName (40)); return; } if (p.y > 496 && i < 6) { stepPar ("mute" + String (i + 1), 1); return; } dragId = id[i]; dragMode = 5; par (dragId)->beginChangeGesture(); screenDrag (p, e); return; }
        if (pop) mainMenu(); return;
    }
    if (home && mode == hc::mSeq)
    {
        if (const int c = seqCell (p); c >= 0) { if (pop) { eng.seq[c] = 0; repaintScreen(); } else eng.post (hc::Cmd::seqCursor, c); return; }
        for (int i = 0; i < 6; ++i) if (bottom (i, 6).contains (p)) { if (i == 0) eng.post (hc::Cmd::seqClick); if (i == 1) choose ("steprate"); if (i == 2) eng.seqLen = jmax (1, eng.seqLen.load() - 1); if (i == 3) eng.seqLen = jmin (16, eng.seqLen.load() + 1); if (i == 4) eng.post (hc::Cmd::seqClear); if (i == 5) { dragMode = 6; dragWhat = 100; } return; }
        if (pop) mainMenu(); return;
    }
    if (home)
    {
        if (p.y > 486) { if (pop) { mainMenu(); return; } if (p.x < 140) proc.stepPreset (-1); else if (p.x > 1100) proc.stepPreset (1); else presetMenu(); return; }
        if (pop) { mainMenu(); return; }
        if (mode == hc::mDrums) { if (R (914, 292, 282, 172).contains (p)) choose ("kit"); return; }
        if (mode == hc::mSample) { if (p.y > 392) { if (! proc.sideActive() && eng.sampleState.load() == 0) status ("ENABLE THE PLUGIN INPUT FIRST"); else eng.post (hc::Cmd::sampleRec); } return; }
        if (p.y < 90) { if (p.x < 620) setPage (pgKey); else setPage (pgSetup); return; }
        if (p.y > 400) { if (p.x < 430) { setPage (pgLoop); eng.post (hc::Cmd::loopSelect, jlimit (0, 5, (int) ((p.x - 38) / 64))); } else setPage (p.x > 980 ? pgModes : pgSounds); return; }
        dragMode = 6; dragWhat = 101; return;                                // glisser l'accord : MIDI des dernieres mesures
    }
    if (page == pgSounds) { if (pop) { learnMenu (hc::tgParam + par ("sound")->getParameterIndex(), "Sound"); return; } if (p.y < 170) { for (int k = 0; k < 6; ++k) if (famCell (k).expanded (7, 10).contains (p)) { soundFam = k; scroll = 0; const auto& fl = soundList (k); if (std::find (fl.begin(), fl.end(), (int) val ("sound")) != fl.end()) showSound(); repaintScreen(); break; } return; }
        const int i = scroll * 2 + (int) ((p.y - 176) / 78) * 2 + (p.x > 612 ? 1 : 0); const auto& sl = soundList (soundFam); if (p.y > 176 && p.y < 566 && isPositiveAndBelow (i, (int) sl.size())) setPar ("sound", (float) sl[(size_t) i] / (float) (hc::numFactorySounds - 1)); return; }
    if (page == pgModes) { for (int i = 0; i < hc::numModes; ++i) if (modeCell (i).contains (p)) { if (pop) learnMenu (hc::tgParam + par ("mode")->getParameterIndex(), "Mode"); else { setPar ("mode", (float) i / (float) (hc::numModes - 1)); if (i == hc::mBeats) { setPar ("beaton", 1); setPage (pgBeats); } } return; } return; }
    if (page == pgLoop)
    {
        for (int i = 0; i < 6; ++i) if (loopRow (i).contains (p)) { if (pop) { PopupMenu m; m.addSubMenu ("Sound", trackSounds (i), eng.disp.tState[i].load() == hc::tPlay); m.addItem (1, "Mute Track", true, val (("mute" + String (i + 1)).toRawUTF8()) > 0.5f); m.addItem (2, "Clear Track"); m.addItem (3, "Clear All Tracks"); show (m, [this, i] (int r) { if (r == 1) stepPar ("mute" + String (i + 1), 1); if (r == 2) proc.engine.post (hc::Cmd::loopClear, i); if (r == 3) proc.engine.post (hc::Cmd::loopClearAll); if (r >= 500) proc.engine.post (hc::Cmd::loopSound, i, (float) (r - 500)); }); return; } eng.post (hc::Cmd::loopSelect, i); if (p.x > 910 && eng.disp.tState[i].load() == hc::tPlay) { auto m = trackSounds (i); show (m, [this, i] (int r) { if (r >= 500) proc.engine.post (hc::Cmd::loopSound, i, (float) (r - 500)); }); } else if (eng.disp.tState[i].load() == hc::tPlay) { dragMode = 6; dragWhat = i; } return; }
        const int sel = eng.disp.sel.load(); for (int i = 0; i < 6; ++i) if (bottom (i, 6).contains (p)) { if (i == 0) { if (eng.disp.tState[sel].load() == hc::tPlay) stepPar ("mute" + String (sel + 1), 1); else eng.post (hc::Cmd::loopClick, sel); } if (i == 1) eng.post (hc::Cmd::transport); if (i == 2) { eng.post (hc::Cmd::capture); status ("CAPTURED"); } if (i == 3) choose ("looplen"); if (i == 4) eng.post (hc::Cmd::loopClear, sel); if (i == 5) { dragMode = 6; dragWhat = 102; } return; }
        return;
    }
    const auto& rs = rows (page); const int v = (int) ((p.y - 102) / 94) + scroll; if (p.y < 102 || ! isPositiveAndBelow (v, (int) rs.size())) { if (pop) mainMenu(); return; } rowSel = v; repaintScreen(); const auto& r = rs[(size_t) v]; if (r.id == nullptr && r.amt == nullptr) { if (! pop) { proc.randomFx(); status ("EFFECTS RANDOMIZED"); } return; } const bool amt = r.amt != nullptr && (r.id == nullptr || p.x > 840);
    if (pop) { auto* q = par (amt ? r.amt : r.id); learnMenu (hc::tgParam + q->getParameterIndex(), q->getName (40)); return; }
    if (amt) { dragId = r.amt; dragMode = 7; dragStart = par (dragId)->getValue(); par (dragId)->beginChangeGesture(); } else choose (r.id);
}
void HitchordEditor::screenDrag (P p, const MouseEvent&) { if (dragMode == 5) par (dragId)->setValueNotifyingHost (jlimit (0.0f, 1.0f, 1.0f - (p.y - 110) / 376.0f)); }
void HitchordEditor::mouseDrag (const MouseEvent& e)
{
    const auto f = toFace (e.position);
    if (dragMode == 1) { for (int i = 0; i < 7; ++i) if (i != uiKey && L::key (i).contains (f)) { proc.engine.post (hc::Cmd::keyUp, uiKey); uiKey = i; proc.engine.post (hc::Cmd::keyDown, i, 0.8f); return; } }
    else if (dragMode == 3) { if (f.getDistanceFrom (stickPos) > 24) stickMoved = true; if (stickMoved) stickTo (dirAt (f)); }
    else if (dragMode == 4) par (dragId)->setValueNotifyingHost (jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f)));
    else if (dragMode == 5) screenDrag (toScreen (f), e);
    else if (dragMode == 7) par (dragId)->setValueNotifyingHost (jlimit (0.0f, 1.0f, dragStart + (float) e.getDistanceFromDragStartX() / (e.mods.isShiftDown() ? 600.0f : 150.0f)));
    else if (dragMode == 6 && e.getDistanceFromDragStart() > 8) { const int w = dragWhat; dragMode = 0; startMidiDrag (w); }
}
void HitchordEditor::mouseUp (const MouseEvent&)
{
    if (dragMode == 1) { proc.engine.post (hc::Cmd::keyUp, uiKey); uiKey = -1; }
    if (dragMode == 2) uiFn = -1;
    if (dragMode == 3)
    {
        stickHeld = false; const bool nav = page != pgHome && groupOf (page) >= 0 && proc.engine.joy.load() == 0;
        if (! stickMoved) { if (proc.engine.joy.load() != 0 && proc.engine.disp.keys.load() == 0) { uiDir = 0; proc.engine.joy = 0; } else { proc.engine.post (hc::Cmd::joyClick); if ((int) val ("mode") != hc::mSeq && proc.engine.disp.keys.load() == 0) setPage (pgLoop); } }
        else if (nav || (bool) proc.uiState.getProperty ("spring", false)) { uiDir = 0; proc.engine.joy = 0; }
        uiDir = proc.engine.joy.load();
    }
    if (dragMode == 4 || dragMode == 5 || dragMode == 7) par (dragId)->endChangeGesture(); dragMode = 0; timerCallback();
}
void HitchordEditor::mouseMove (const MouseEvent& e)
{
    const auto f = toFace (e.position), p = toScreen (f); const bool in = L::screen.contains (f), was = ! hover.isOrigin(); if (! in && ! was) return; const P q = in ? p : P(); if (q.getDistanceFrom (hover) > 4) { hover = q; repaintScreen(); }
}
void HitchordEditor::mouseDoubleClick (const MouseEvent& e) { const auto f = toFace (e.position); if (e.mods.isPopupMenu()) return; if (L::wheel.contains (f)) { static const char* wid[4] = { "volume", "cutoff", "attack", "release" }; const char* id = wid[jlimit (0, 3, (int) proc.uiState.getProperty ("wheel", 0))]; setPar (id, par (id)->getDefaultValue()); } else if (L::screen.contains (f) && rows (page).size() > 0 && dragId.isNotEmpty() && toScreen (f).x > 840) setPar (dragId, par (dragId)->getDefaultValue()); }
void HitchordEditor::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    proc.touched();
    const auto f = toFace (e.position), p = toScreen (f); const int d = w.deltaY > 0 ? 1 : -1; if (w.deltaY == 0) return;
    if (L::wheel.expanded (20).contains (f)) { static const char* wid[4] = { "volume", "cutoff", "attack", "release" }; const char* id = wid[jlimit (0, 3, (int) proc.uiState.getProperty ("wheel", 0))]; setPar (id, par (id)->getValue() + w.deltaY * 0.08f); return; }
    if (! L::screen.contains (f)) return; if (page == pgSounds) { scroll = jlimit (0, scrollMax(), scroll - d); repaintScreen(); return; }
    const auto& rs = rows (page); if (rs.empty()) { if (page == pgHome && p.y > 486) proc.stepPreset (-d); return; } const int v = (int) ((p.y - 102) / 94) + scroll;
    if (p.x > 560 && isPositiveAndBelow (v, (int) rs.size()) && (rs[(size_t) v].id != nullptr || rs[(size_t) v].amt != nullptr)) { const auto& r = rs[(size_t) v]; stepPar (r.amt && (r.id == nullptr || p.x > 840) ? r.amt : r.id, d, false); } else { scroll = jlimit (0, jmax (0, (int) rs.size() - 5), scroll - d); repaintScreen(); }
}
void HitchordEditor::startMidiDrag (int w)
{
    const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("Hitchord"); const auto f = dir.getChildFile ((w == 100 ? "Hitchord Sequence " : w == 101 ? "Hitchord Take " : w == 102 ? "Hitchord Loops " : "Hitchord Track " + String (w + 1) + " ") + Time::getCurrentTime().formatted ("%H%M%S") + ".mid");
    const bool ok = w == 100 ? proc.writeSeqMidi (f) : w == 101 ? proc.writeRecentMidi (f) : proc.writeMidi (f, w == 102 ? -1 : w); if (! ok) { status ("NOTHING TO DRAG YET"); return; } status ("DROP ON A TRACK", 4); performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [] {});
}

// ================================================================================================ menus
void HitchordEditor::show (PopupMenu& m, std::function<void (int)> cb, Rectangle<int> bar) { m.setLookAndFeel (&menuLnf); m.showMenuAsync (bar.isEmpty() ? PopupMenu::Options().withMousePosition() : NineHandsWindow::centredOn (m, menuLnf, bar), [safe = Component::SafePointer<HitchordEditor> (this), cb] (int r) { if (safe != nullptr && r != 0) cb (r); }); }
void HitchordEditor::addLearn (PopupMenu& m, int t) { const auto s = proc.mappingText (t); NineHandsMenu::addItem (m, 8001, "MIDI Learn", NineHandsMenu::icoMidi); NineHandsMenu::addItem (m, 8002, s.isEmpty() ? "Clear MIDI" : "Clear MIDI (" + s + ")", NineHandsMenu::icoClear, s.isNotEmpty()); }
bool HitchordEditor::handleLearn (int r, int t) { if (r == 8001) { proc.learn (t); lastLearn = t; setPage (pgHome); statusText = "MIDI LEARN  MOVE A CONTROL"; return true; } if (r == 8002) { proc.forget (t); return true; } return false; }
void HitchordEditor::learnMenu (int t, const String& n) { PopupMenu m; NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoMidi, NineHandsMenu::kAccent, n, proc.mappingText (t)); addLearn (m, t); show (m, [this, t] (int r) { handleLearn (r, t); }); }
void HitchordEditor::keyMenu (int i)
{
    auto& e = proc.engine; PopupMenu m, inv, oct, lk; static const char* in[3] = { "Root Position", "1st Inversion", "2nd Inversion" }; NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoKnob, NineHandsMenu::kAccent, "Chord " + String (i + 1), chordText ((int) val ("key"), 1u | (uint32_t) i << 1 | (uint32_t) e.keyLock[i].load() << 4));
    for (int j = 0; j < 3; ++j) inv.addItem (100 + j, in[j], true, e.keyInv[i].load() == j); for (int j = -2; j <= 2; ++j) oct.addItem (112 + j, j > 0 ? "+" + String (j) : String (j), true, e.keyOct[i].load() == j); for (int j = 0; j <= 10; ++j) lk.addItem (120 + j, j == 0 ? String ("Off") : String (hc::joyLabel ((int) val ("joymode"), j)) + "   " + chordText ((int) val ("key"), 1u | (uint32_t) i << 1 | (uint32_t) j << 4), true, e.keyLock[i].load() == j);
    m.addSubMenu ("Inversion", inv); m.addSubMenu ("Octave", oct); NineHandsMenu::addSubMenu (m, "Lock Chord Colour", lk, NineHandsMenu::icoLatch); NineHandsMenu::addItem (m, 140, "Reset This Chord", NineHandsMenu::icoClear); m.addSeparator(); addLearn (m, hc::tgKey1 + i);
    show (m, [this, i] (int r) { auto& x = proc.engine; if (handleLearn (r, hc::tgKey1 + i)) return; if (r >= 100 && r < 103) x.keyInv[i] = r - 100; else if (r >= 110 && r < 115) x.keyOct[i] = r - 112; else if (r >= 120 && r < 131) x.keyLock[i] = r - 120; else if (r == 140) x.keyInv[i] = x.keyOct[i] = x.keyLock[i] = 0; });
}
void HitchordEditor::stickMenu()
{
    PopupMenu m, md, ln; const bool sp = proc.uiState.getProperty ("spring", false); const int c = (int) val ("joymode"); NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoKnob, NineHandsMenu::kAccent, "Joystick", hc::joyNames[c]); for (int i = 0; i < hc::numJoy; ++i) m.addItem (10 + i, hc::joyNames[i], true, i == c); m.addSeparator();
    m.addItem (20, "Stay In Place (Click The Centre To Release)", true, ! sp); m.addItem (21, "Spring Back", true, sp); m.addSeparator(); static const char* n[3] = { "Left / Right", "Up / Down", "Click" }; for (int i = 0; i < 3; ++i) { const auto s = proc.mappingText (hc::tgStickX + i); NineHandsMenu::addItem (ln, 30 + i, String (n[i]) + (s.isEmpty() ? "" : "  (" + s + ")"), NineHandsMenu::icoMidi); } NineHandsMenu::addItem (ln, 40, "Clear Joystick MIDI", NineHandsMenu::icoClear); NineHandsMenu::addSubMenu (m, "MIDI Learn", ln, NineHandsMenu::icoMidi);
    show (m, [this] (int r) { if (r >= 10 && r < 15) setPar ("joymode", (float) (r - 10) / 4.0f); if (r == 20 || r == 21) { proc.uiState.setProperty ("spring", r == 21, nullptr); if (r == 21) { uiDir = 0; proc.engine.joy = 0; } } if (r >= 30 && r < 33) handleLearn (8001, hc::tgStickX + r - 30); if (r == 40) for (int i = 0; i < 3; ++i) proc.forget (hc::tgStickX + i); });
}
void HitchordEditor::wheelMenu()
{
    static const char* n[4] = { "Volume", "Filter Cutoff", "Attack", "Release" }; static const char* wid[4] = { "volume", "cutoff", "attack", "release" }; const int c = jlimit (0, 3, (int) proc.uiState.getProperty ("wheel", 0)); const int t = hc::tgParam + par (wid[c])->getParameterIndex(); PopupMenu m; NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoKnob, NineHandsMenu::kAccent, "Wheel", n[c]); for (int i = 0; i < 4; ++i) m.addItem (1 + i, n[i], true, i == c); m.addSeparator(); addLearn (m, t);
    show (m, [this, t] (int r) { if (handleLearn (r, t)) return; if (r >= 1 && r <= 4) { proc.uiState.setProperty ("wheel", r - 1, nullptr); if (r == 2 && val ("filter") < 0.5f) setPar ("filter", 1); ask (px (L::wheel.expanded (40, 70))); } });
}
void HitchordEditor::presetMenu()                                             // centre sur la barre de presets
{
    PopupMenu m; StringArray tags; for (auto& f : factoryPresets()) tags.addIfNotAlreadyThere (f.tag); const auto& fp = factoryPresets();
    for (auto& t : tags) { PopupMenu s; for (size_t i = 0; i < fp.size(); ++i) if (t == fp[i].tag) s.addItem ((int) i + 1, fp[i].name, true, proc.presetIdx == (int) i); NineHandsMenu::addSubMenu (m, t, s, NineHandsMenu::icoPreset); }
    auto files = HitchordProcessor::userFolder().getChildFile ("Presets").findChildFiles (File::findFiles, false, "*.hitchord"); files.sort();
    if (! files.isEmpty()) { PopupMenu s; for (int i = 0; i < files.size(); ++i) s.addItem (1000 + i, files[i].getFileNameWithoutExtension()); m.addSeparator(); NineHandsMenu::addSubMenu (m, "My Presets", s, NineHandsMenu::icoPreset); }
    show (m, [this, files] (int r) { if (r >= 1000) proc.loadPreset (files[r - 1000]); else if (r > 0) proc.loadFactory (r - 1); }, localAreaToGlobal (pillPx()));
}
void HitchordEditor::mainMenu()
{
    PopupMenu m, midi; NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoPedal, col[eLed], "Hitchord", "Chord Synthesizer  v" JucePlugin_VersionString);
    NineHandsMenu::addItem (m, 1, "Load Preset...", NineHandsMenu::icoLoad); NineHandsMenu::addItem (m, 2, "Save Preset...", NineHandsMenu::icoSave); m.addSeparator(); NineHandsMenu::addItem (m, 70, "Undo  (Ctrl+Z)", NineHandsMenu::icoNone, proc.canUndo()); NineHandsMenu::addItem (m, 71, "Redo  (Ctrl+Shift+Z)", NineHandsMenu::icoNone, proc.canRedo()); NineHandsMenu::addItem (m, 72, "Randomize Effects", NineHandsMenu::icoKnob); m.addSeparator(); int hs[numSizes]; for (int i = 0; i < numSizes; ++i) hs[i] = sizeH[i]; m.addSubMenu ("Plugin Size", NineHandsWindow::sizeMenu (plug, numSizes, sizeNames, hs, getHeight())); m.addSubMenu ("Glow", NineHandsWindow::glowMenu (glow)); NineHandsMenu::addSubMenu (m, "Skin", skinMenu(), NineHandsMenu::icoGlow);
    const std::pair<int, const char*> tg[] = { { hc::tgSustain, "Sustain Pedal" }, { hc::tgCapture, "Capture" }, { hc::tgTransport, "Play / Pause Loops" } }; int id = 50; for (auto& [t, n] : tg) { const auto s = proc.mappingText (t); NineHandsMenu::addItem (midi, id++, "Learn: " + String (n) + (s.isEmpty() ? "" : "  (" + s + ")"), NineHandsMenu::icoMidi); }
    NineHandsMenu::addItem (midi, 53, "Learn: Chord Morph", NineHandsMenu::icoMidi); NineHandsMenu::addItem (midi, 54, "Learn: Filter Cutoff", NineHandsMenu::icoMidi); midi.addSeparator(); NineHandsMenu::addItem (midi, 60, "Clear All MIDI", NineHandsMenu::icoClear); NineHandsMenu::addItem (midi, 61, "Panic (All Notes Off)", NineHandsMenu::icoClear); NineHandsWindow::addProgramChangeInfo (midi); NineHandsMenu::addSubMenu (m, "MIDI", midi, NineHandsMenu::icoMidi);
    show (m, [this] (int r)
    {
        if (handleSkin (r)) return; int inst = sizeIdx(); if (const int s = NineHandsWindow::handleSize (r, plug, numSizes, inst); s >= 0) { proc.uiSizeIdx = inst; applySize (s); return; } if (const int gl = NineHandsWindow::handleGlow (r, plug); gl > 0) { glow = gl; repaint(); return; }
        const auto dir = HitchordProcessor::userFolder().getChildFile ("Presets"); if (r == 1) { chooser = std::make_unique<FileChooser> ("Load preset", dir, "*.hitchord"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult().existsAsFile() && ! proc.loadPreset (c.getResult())) status ("UNREADABLE PRESET"); }); }
        if (r == 2) { dir.createDirectory(); chooser = std::make_unique<FileChooser> ("Save Preset", dir.getChildFile (proc.presetName + ".hitchord"), "*.hitchord"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { auto f = c.getResult(); if (f != File()) status (proc.savePreset (NineHandsSettings::withExtension (f, "hitchord")) ? "PRESET SAVED" : "NOT SAVED"); }); }
        if (r == 70) status (proc.undo() ? "UNDO" : "NOTHING TO UNDO", 1.2f); if (r == 71) status (proc.redo() ? "REDO" : "NOTHING TO REDO", 1.2f); if (r == 72) { proc.randomFx(); status ("EFFECTS RANDOMIZED"); }
        if (r >= 50 && r < 53) { const int t[3] = { hc::tgSustain, hc::tgCapture, hc::tgTransport }; handleLearn (8001, t[r - 50]); } if (r == 53) handleLearn (8001, hc::tgParam + par ("morph")->getParameterIndex()); if (r == 54) { setPar ("filter", 1); handleLearn (8001, hc::tgParam + par ("cutoff")->getParameterIndex()); } if (r == 60) proc.forgetAll(); if (r == 61) proc.engine.post (hc::Cmd::panic);
    });
}

// ================================================================================================ skins
File HitchordEditor::skinFolder() { return HitchordProcessor::userFolder().getChildFile ("Skins"); }
String HitchordEditor::startupSkin() { const auto s = skinFolder().getChildFile ("Startup skin.txt").loadFileAsString().trim(); return s.isEmpty() ? String (factorySkins()[0].id) : s; }
void HitchordEditor::setStartupSkin (const String& s) { skinFolder().createDirectory(); skinFolder().getChildFile ("Startup skin.txt").replaceWithText (s); }
Colour HitchordEditor::colour (int e) const { return col[(size_t) jlimit (0, numElements - 1, e)]; }
void HitchordEditor::loadSkinFromState()
{
    const auto old = col; skinId = proc.uiState.getProperty ("skin", factorySkins()[0].id).toString(); const Skin* s = &factorySkins()[0]; for (auto& f : factorySkins()) if (skinId == f.id) s = &f;
    for (int e = 0; e < numElements; ++e) { const auto v = proc.uiState.getProperty ("c" + String (e)).toString(); col[(size_t) e] = skinId == "custom" && v.isNotEmpty() ? Colour::fromString (v).withAlpha (1.0f) : Colour (s->c[e]); } if (old != col) { artSettle = 1; repaint(); }
}
void HitchordEditor::applySkin (const String& id) { proc.uiState.setProperty ("skin", id, nullptr); proc.uiState.removeProperty ("skinName", nullptr); loadSkinFromState(); }
void HitchordEditor::setColour (int e, Colour c)
{
    if (skinId != "custom") { for (int i = 0; i < numElements; ++i) proc.uiState.setProperty ("c" + String (i), col[(size_t) i].toString(), nullptr); skinId = "custom"; proc.uiState.setProperty ("skin", "custom", nullptr); }
    proc.uiState.removeProperty ("skinName", nullptr); col[(size_t) e] = c.withAlpha (1.0f); proc.uiState.setProperty ("c" + String (e), col[(size_t) e].toString(), nullptr); if (artSettle == 0) artSettle = 3; repaint();
}
bool HitchordEditor::saveSkin (const File& f) { auto* o = new DynamicObject(); o->setProperty ("name", f.getFileNameWithoutExtension()); for (int e = 0; e < numElements; ++e) o->setProperty (elementNames[e], col[(size_t) e].toDisplayString (false)); f.getParentDirectory().createDirectory(); return f.replaceWithText (JSON::toString (var (o))); }
bool HitchordEditor::loadSkin (const File& f)
{
    const auto v = JSON::parse (f); if (! v.isObject()) { if (! proc.uiState.hasProperty ("skin")) proc.uiState.setProperty ("skin", factorySkins()[0].id, nullptr); return false; } const auto& d = factorySkins()[0]; for (int e = 0; e < numElements; ++e) proc.uiState.setProperty ("c" + String (e), v.hasProperty (elementNames[e]) ? Colour::fromString ("ff" + v[elementNames[e]].toString()).toString() : Colour (d.c[e]).toString(), nullptr); proc.uiState.setProperty ("skin", "custom", nullptr); proc.uiState.setProperty ("skinName", f.getFileNameWithoutExtension(), nullptr); loadSkinFromState(); return true;
}
void HitchordEditor::askSaveSkin()
{
    nameBox = std::make_unique<AlertWindow> ("Save skin", "Skin name", MessageBoxIconType::NoIcon, this); nameBox->addTextEditor ("name", proc.uiState.getProperty ("skinName", "My skin").toString()); nameBox->addButton ("Save", 1, KeyPress (KeyPress::returnKey)); nameBox->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    nameBox->enterModalState (true, ModalCallbackFunction::create ([safe = Component::SafePointer<HitchordEditor> (this)] (int r) { if (safe == nullptr) return; const auto n = File::createLegalFileName (safe->nameBox->getTextEditorContents ("name").trim()); safe->nameBox->setVisible (false); if (r == 1 && n.isNotEmpty()) { const bool ok = safe->saveSkin (skinFolder().getChildFile (n + ".hitchordskin")); if (ok) safe->proc.uiState.setProperty ("skinName", n, nullptr); safe->status (ok ? "SKIN SAVED" : "NOT SAVED"); } }));
}
static Array<File> userSkins (const File& d) { auto l = d.findChildFiles (File::findFiles, false, "*.hitchordskin"); l.sort(); return l; }
PopupMenu HitchordEditor::skinMenu()
{
    PopupMenu m, st_, del; const auto us = userSkins (skinFolder()); const auto nm = proc.uiState.getProperty ("skinName").toString(), start = startupSkin(); m.addSectionHeader ("Factory"); int i = 0; for (auto& s : factorySkins()) { m.addItem (900 + i, s.name, true, skinId == s.id); st_.addItem (2100 + i, s.name, true, start == s.id); ++i; }
    if (! us.isEmpty()) { m.addSeparator(); m.addSectionHeader ("My Skins"); st_.addSeparator(); for (int j = 0; j < us.size(); ++j) { const auto n = us[j].getFileNameWithoutExtension(); m.addItem (1900 + j, n, true, skinId == "custom" && nm == n); st_.addItem (2200 + j, n, true, start == "u:" + n); del.addItem (2000 + j, n); } }
    m.addSeparator(); NineHandsMenu::addItem (m, 950, "Edit Colours...", NineHandsMenu::icoGlow); NineHandsMenu::addItem (m, 951, "Save Skin...", NineHandsMenu::icoSave); m.addSubMenu ("Startup Skin", st_); if (! us.isEmpty()) NineHandsMenu::addSubMenu (m, "Delete Skin", del, NineHandsMenu::icoClear); NineHandsMenu::addItem (m, 952, "Import Skin...", NineHandsMenu::icoLoad); NineHandsMenu::addItem (m, 953, "Export Skin...", NineHandsMenu::icoSave); NineHandsMenu::addItem (m, 954, "Open Skins Folder", NineHandsMenu::icoLoad); return m;
}

class ColourPanel : public Component, private ChangeListener
{
public:
    ColourPanel (HitchordEditor& e, Typeface::Ptr m) : ed (&e), med (m)
    {
        pick.setColour (ColourSelector::backgroundColourId, Colours::transparentBlack); pick.setColour (ColourSelector::labelTextColourId, Colour (0xffc9cfd6)); pick.addChangeListener (this); addAndMakeVisible (pick); lnf.med = med; save.setLookAndFeel (&lnf); save.setColour (TextButton::buttonColourId, Colour (0xff2a3036)); save.onClick = [this] { if (ed != nullptr) ed->askSaveSkin(); }; addAndMakeVisible (save); setSize (430, 344); select (0);
    }
    ~ColourPanel() override { save.setLookAndFeel (nullptr); }
    void resized() override { pick.setBounds (158, 4, getWidth() - 162, 296); save.setBounds (getWidth() - 130, getHeight() - 36, 120, 28); }
    void paint (Graphics& g) override { g.fillAll (Colour (0xff1b1d21)); g.setFont (Font (FontOptions (med).withHeight (14))); for (int i = 0; i < numElements; ++i) { const auto r = row (i); if (i == sel) { g.setColour (NineHandsMenu::kAccent.withAlpha (0.22f)); g.fillRoundedRectangle (r.toFloat(), 6); } const auto s = Rectangle<float> (16, 16).withCentre ({ (float) r.getX() + 16, (float) r.getCentreY() }); g.setColour (ed ? ed->colour (i) : Colours::grey); g.fillRoundedRectangle (s, 4); g.setColour (Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (s, 4, 1); g.setColour (i == sel ? Colours::white : Colour (0xffb9c0c8)); g.drawText (elementNames[i], r.withTrimmedLeft (32), Justification::centredLeft, false); } }
    void mouseDown (const MouseEvent& e) override { for (int i = 0; i < numElements; ++i) if (row (i).contains (e.getPosition())) select (i); }
private:
    Rectangle<int> row (int i) const { return { 6, 10 + i * 35, 146, 31 }; }
    void select (int i) { sel = i; ignore = true; if (ed) pick.setCurrentColour (ed->colour (i), dontSendNotification); ignore = false; repaint(); }
    void changeListenerCallback (ChangeBroadcaster*) override { if (! ignore && ed != nullptr && pick.getCurrentColour().withAlpha (1.0f) != ed->colour (sel)) { ed->setColour (sel, pick.getCurrentColour()); repaint(); } }
    Component::SafePointer<HitchordEditor> ed; Typeface::Ptr med; int sel = 0; bool ignore = false; struct Lnf : LookAndFeel_V4 { Typeface::Ptr med; Font getTextButtonFont (TextButton&, int) override { return Font (FontOptions (med).withHeight (14)); } } lnf; TextButton save { "Save Skin..." }; ColourSelector pick { ColourSelector::showColourAtTop | ColourSelector::showSliders | ColourSelector::showColourspace | ColourSelector::editableColour };
};
bool HitchordEditor::handleSkin (int r)
{
    const auto us = userSkins (skinFolder()); const int nf = (int) factorySkins().size();
    if (r >= 900 && r < 900 + nf) { applySkin (factorySkins()[(size_t) (r - 900)].id); return true; } if (r >= 1900 && r < 2000) { if (r - 1900 < us.size()) loadSkin (us[r - 1900]); return true; } if (r >= 2000 && r < 2100) { if (r - 2000 < us.size()) us[r - 2000].moveToTrash(); return true; } if (r >= 2100 && r < 2100 + nf) { setStartupSkin (factorySkins()[(size_t) (r - 2100)].id); return true; } if (r >= 2200 && r < 2300) { if (r - 2200 < us.size()) setStartupSkin ("u:" + us[r - 2200].getFileNameWithoutExtension()); return true; }
    if (r == 950) { const auto p = getMouseXYRelative(); CallOutBox::launchAsynchronously (std::make_unique<ColourPanel> (*this, med), { p.x, p.y, 1, 1 }, this); return true; } if (r == 951) { askSaveSkin(); return true; }
    if (r == 952) { chooser = std::make_unique<FileChooser> ("Import skin", File(), "*.hitchordskin"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { const auto f = c.getResult(); if (! f.existsAsFile()) return; if (! loadSkin (f)) { status ("UNREADABLE SKIN"); return; } skinFolder().createDirectory(); f.copyFileTo (skinFolder().getChildFile (f.getFileName())); }); return true; }
    if (r == 953) { chooser = std::make_unique<FileChooser> ("Export skin", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (proc.uiState.getProperty ("skinName", "My skin").toString() + ".hitchordskin"), "*.hitchordskin"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { if (c.getResult() != File()) saveSkin (NineHandsSettings::withExtension (c.getResult(), "hitchordskin")); }); return true; }
    if (r == 954) { skinFolder().createDirectory(); skinFolder().revealToUser(); return true; } return false;
}
