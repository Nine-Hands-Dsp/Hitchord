#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

//==============================================================================
// Hitchord : harmonie. 7 touches = degres de la gamme, joystick = 10 transformations,
// voicings (ouvert / serre / large, voice leading, graves degages), basse.
//==============================================================================
namespace hc
{
constexpr int numKeys = 7;

inline const char* noteName (int pc, bool flats)
{
    static const char* s[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    static const char* f[] = { "C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B" };
    pc = ((pc % 12) + 12) % 12;
    return flats ? f[pc] : s[pc];
}

enum Scale { Major, Minor, HarmMinor, MelMinor, MajPent, MinPent, Blues, Dorian, Mixolydian, Lydian, numScales };
inline const char* const scaleNames[numScales] = { "Major","Minor","Harmonic Minor","Melodic Minor","Major Penta","Minor Penta","Blues","Dorian","Mixolydian","Lydian" };

// gamme a 7 notes qui donne la couleur des accords
inline const std::array<int,7>& parentScale (int s)
{
    static const std::array<int,7> t[numScales] = {
        {0,2,4,5,7,9,11}, {0,2,3,5,7,8,10}, {0,2,3,5,7,8,11}, {0,2,3,5,7,9,11}, {0,2,4,5,7,9,11}, {0,2,3,5,7,8,10},
        {0,3,4,5,7,9,10}, {0,2,3,5,7,9,10}, {0,2,4,5,7,9,10}, {0,2,4,6,7,9,11} };
    return t[s];
}

enum Type : uint8_t { MajT, MinT, DimT, AugT, Sus4, Sus2, Six, MinSix, Dom7, Maj7, Min7, Dom9, Maj9, Min9, Dim7, HalfDim, Dom7s9, Sus47,
                      Add11, Add9, MinAdd9, Min11, MinMaj7, Maj13, Dom7b9, Dom7alt, SixNine, Power, numTypes };
struct TypeDef { const char* suffix; int n; int iv[6]; };
inline const TypeDef& typeDef (int t)
{
    static const TypeDef d[numTypes] = {
        {"",3,{0,4,7}}, {"m",3,{0,3,7}}, {"dim",3,{0,3,6}}, {"aug",3,{0,4,8}}, {"sus4",3,{0,5,7}}, {"sus2",3,{0,2,7}}, {"6",4,{0,4,7,9}}, {"m6",4,{0,3,7,9}},
        {"7",4,{0,4,7,10}}, {"maj7",4,{0,4,7,11}}, {"m7",4,{0,3,7,10}}, {"9",5,{0,4,7,10,14}}, {"maj9",5,{0,4,7,11,14}}, {"m9",5,{0,3,7,10,14}},
        {"dim7",4,{0,3,6,9}}, {"m7b5",4,{0,3,6,10}}, {"7#9",5,{0,4,7,10,15}}, {"7sus4",4,{0,5,7,10}}, {"add11",4,{0,4,7,17}}, {"add9",4,{0,4,7,14}},
        {"m(add9)",4,{0,3,7,14}}, {"m11",6,{0,3,7,10,14,17}}, {"m(maj7)",4,{0,3,7,11}}, {"maj13",6,{0,4,7,11,14,21}}, {"7b9",5,{0,4,7,10,13}},
        {"7alt",5,{0,4,8,10,15}}, {"6/9",5,{0,4,7,9,14}}, {"5",3,{0,7,12}} };
    return d[t];
}

struct Chord { int root = 0; int type = MajT; int degree = 0; };     // root : demi-tons au-dessus de la tonalite

// demi-tons de la fondamentale de chaque touche
inline int degreeRoot (int scale, int k)
{
    static const int majP[7] = {0,2,4,7,9,12,14}, minP[7] = {0,3,5,7,10,12,15}, blu[7] = {0,3,5,6,7,10,12};
    switch (scale) { case MajPent: return majP[k]; case MinPent: return minP[k]; case Blues: return blu[k]; default: return parentScale (scale)[(size_t) k]; }
}

inline Chord baseChord (int scale, int k)
{
    Chord c; c.degree = k; c.root = degreeRoot (scale, k);
    if (scale == Blues) { static const uint8_t t[7] = { Dom7, MajT, Dom7, DimT, Dom7, MajT, Dom7 }; c.type = t[k]; return c; }
    const auto& p = parentScale (scale);
    int d = 0; for (int i = 0; i < 7; ++i) if (p[(size_t) i] == c.root % 12) d = i;
    auto at = [&] (int i) { return p[(size_t) ((d + i) % 7)] + 12 * ((d + i) / 7) - p[(size_t) d]; };
    const int th = at (2), fi = at (4);
    c.type = th == 4 ? (fi == 8 ? AugT : MajT) : (fi == 6 ? DimT : MinT);
    return c;
}

enum JoyMode { jDefault, jExtend, jChrom, jBorrow, jClassic, numJoy };
inline const char* const joyNames[numJoy] = { "Default","Extend","Chromatic","Borrow","Classic" };
// directions : 0 centre, 1 haut, puis sens horaire (2 haut-droite, 3 droite ... 8 haut-gauche)
inline const char* joyLabel (int mode, int dir)
{
    static const char* t[numJoy][9] = {
        { "", "min","7","maj7","9","sus4","6","dim","aug" },
        { "", "min","9","add11","m11","7#9","add9","7sus","m7b5" },
        { "", "mM7","alt","+1","m7b5","13","6/9","-1","7b9" },
        { "", "V7","bVII7","dim7","m7b5","flip","7th","bVI","bII7" },
        { "", "min","7","maj7","9","sus4","6","dim","aug" } };
    if (dir > 8) return dir == 9 ? "5" : mode == jExtend ? "sus2" : "add9";      // les deux positions intermediaires, de part et d'autre du bas
    return t[mode][dir];
}

// angle de chaque direction autour du joystick, en degres, sens horaire depuis le haut : dix positions regulieres, tous les 36 degres
// (min, 7, maj7, 9, add9, sus4, 5, 6, dim, aug).
inline float joyAngle (int dir) { static const float a[11] = { 0, 0, 36, 72, 108, 180, 252, 288, 324, 216, 144 }; return a[dir < 0 || dir > 10 ? 0 : dir]; }
// direction la plus proche d'un point (x a droite, y vers le haut) ; prev = direction en cours, un peu collante pour ne pas hesiter a la frontiere.
// hw = joystick MIDI : ses huit directions franches gardent leur accord, add9 et 5 se glissent de part et d'autre du bas.
inline int joyDirAt (float x, float y, int prev, bool hw = false)
{
    static const float h[11] = { 0, 0, 45, 90, 130, 180, 230, 270, 315, 204, 156 };
    const float a = std::atan2 (x, y) * 57.29578f; int best = 1; float bd = 1e9f;
    for (int d = 1; d <= 10; ++d) { float q = std::abs (a - (hw ? h[d] : joyAngle (d))); while (q > 180) q = std::abs (q - 360); if (d == prev) q -= 5; if (q < bd) { bd = q; best = d; } }
    return best;
}
inline int joy8 (int dir) { return dir > 8 ? 5 : dir; }                   // menus, Lead, Drums : huit directions, le bas absorbe ses deux voisines

inline bool isMinorish (int t) { return t == MinT || t == DimT || t == Min7 || t == MinSix || t == Min9 || t == HalfDim; }

inline Chord applyJoy (Chord c, int mode, int dir, int scale)
{
    if (dir == 0) return c;
    if (dir > 8) { c.type = dir == 9 ? Power : mode == jExtend ? Sus2 : isMinorish (c.type) ? MinAdd9 : Add9; return c; }
    const bool mn = isMinorish (c.type), dim = c.type == DimT;
    const int dom = (scale == Blues) || (! mn && c.root % 12 == 7 && scale != Lydian);       // 5e degre majeur : 7e mineure
    auto set = [&c] (int t, int shift = 0) { c.type = t; c.root = (c.root + shift + 12) % 12; return c; };
    switch (mode)
    {
        case jDefault: case jClassic:
            switch (dir) {
                case 1: return set (dim ? MinT : mn ? MajT : MinT);
                case 2: return set (Dom7);
                case 3: return set (dim ? HalfDim : mn ? Min7 : Maj7);
                case 4: return set (mn ? Min9 : dom ? Dom9 : Maj9);
                case 5: return set (Sus4);
                case 6: return set (mn ? Sus2 : Six);
                case 7: return set (dim ? MinT : DimT);
                default: return set (AugT); }
        case jExtend:
            switch (dir) {
                case 1: return set (dim ? MinT : mn ? MajT : MinT);
                case 2: return set (Dom9);      case 3: return set (Add11);     case 4: return set (Min11);
                case 5: return set (Dom7s9);    case 6: return set (mn ? MinAdd9 : Add9);
                case 7: return set (Sus47);     default: return set (HalfDim); }
        case jChrom:
            switch (dir) {
                case 1: return set (MinMaj7);   case 2: return set (Dom7alt);   case 3: return set (c.type, 1);
                case 4: return set (HalfDim);   case 5: return set (Maj13);     case 6: return set (SixNine);
                case 7: return set (c.type, -1); default: return set (Dom7b9); }
        default:
            switch (dir) {
                case 1: return set (Dom7, 7);   case 2: return set (Dom7, -2);  case 3: return set (Dim7, 1);
                case 4: return set (HalfDim);   case 5: return set (mn ? MajT : MinT); case 6: return set (mn ? Maj7 : Min7);
                case 7: return set (MajT, 8);   default: return set (Dom7, 1); }
    }
}

inline void chordName (char* out, size_t n, const Chord& c, int key, bool flats)
{
    std::snprintf (out, n, "%s%s", noteName (key + c.root, flats), typeDef (c.type).suffix);
}
// orthographe : tonalites a bemols
inline bool usesFlats (int key, int scale)
{
    static const int up[numScales] = { 0, 3, 3, 3, 0, 3, 3, 10, 5, 7 };
    const int p = (key + up[scale]) % 12;
    return p == 5 || p == 10 || p == 3 || p == 8 || p == 1;
}

struct Voicing { int n = 0; int note[6] {}; int bass = -1; };
enum Spread { Close, Open, Wide, numSpread };

inline Voicing voice (const Chord& c, int key, int octave, int inversion, int spread, bool lead, bool clearLow, int bassMode, bool classic9, const Voicing* prev)
{
    const auto& td = typeDef (c.type);
    const int root = 55 + (((key + c.root - 7) % 12) + 12) % 12;             // sol2..fa#3 : la basse tombe entre sol0 et fa#1 (guitare 7 cordes)
    auto build = [&] (int inv)
    {
        Voicing v; v.n = td.n;
        for (int i = 0; i < td.n; ++i) v.note[i] = root + td.iv[i];
        if (classic9 && td.n >= 5) v.note[v.n - 1] = root + 12 + td.iv[1];    // 9e « classic » : tierce doublee en haut
        std::sort (v.note, v.note + v.n);
        for (int k = 0; k < inv; ++k)  { v.note[0] += 12; std::sort (v.note, v.note + v.n); }
        for (int k = 0; k > inv; --k)  { v.note[v.n - 1] -= 12; std::sort (v.note, v.note + v.n); }
        return v;
    };
    Voicing best = build (inversion);
    if (lead && prev != nullptr && prev->n > 0)
    {
        double bd = 1e9, pm = 0; for (int i = 0; i < prev->n; ++i) pm += prev->note[i]; pm /= prev->n;
        for (int inv = -3; inv <= 3; ++inv)
        {
            auto v = build (inv);
            double d = 0, m = 0;
            for (int i = 0; i < v.n; ++i) { int nd = 99; for (int j = 0; j < prev->n; ++j) nd = std::min (nd, std::abs (v.note[i] - prev->note[j])); d += nd; m += v.note[i]; }
            m /= v.n; d += 0.6 * std::abs (m - pm) + 0.25 * std::abs (m - 62.0);
            if (d < bd) { bd = d; best = v; }
        }
    }
    const Voicing leadRef = best;
    if (spread == Open && best.n >= 3) { best.note[best.n - 2] -= 12; std::sort (best.note, best.note + best.n); }
    if (spread == Wide) { for (int i = 1; i < best.n; i += 2) best.note[i] += 12; std::sort (best.note, best.note + best.n); }
    for (int i = 0; i < best.n; ++i)
    {
        best.note[i] += 12 * octave;
        if (clearLow) while (best.note[i] < 53) best.note[i] += 12;
        best.note[i] = std::clamp (best.note[i], 12, 115);
    }
    std::sort (best.note, best.note + best.n);
    best.n = (int) (std::unique (best.note, best.note + best.n) - best.note);
    (void) leadRef;
    if (bassMode == 1) best.bass = root - 24;
    if (bassMode == 2) best.bass = root - 24 + (isMinorish (c.type) ? 3 : c.type == Sus4 ? 5 : c.type == Sus2 ? 2 : 7);
    if (best.bass >= 0) best.bass = std::clamp (best.bass + 12 * octave, 19, 60);
    return best;
}

// note de gamme la plus proche (melodie toujours juste)
inline int snapToScale (int note, int key, int scale)
{
    const auto& p = parentScale (scale);
    for (int d = 0; d < 7; ++d)
        for (int s : { -d, d })
        {
            const int pc = (((note + s - key) % 12) + 12) % 12;
            for (int x : p) if (x == pc) return note + s;
        }
    return note;
}
} // namespace hc
