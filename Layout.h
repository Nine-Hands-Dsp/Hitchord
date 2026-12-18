#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
// Repere de la facade : 2800 x 1800 unites (= pixels de l'image)
namespace L
{
using R = juce::Rectangle<float>;
constexpr float W = 2800, H = 1800, corner = 150;
constexpr float KW = 350, G = 20, X0 = 1230, FW = (4 * KW + G) / 3;
inline R key (int k)      // k = 0..6 (accords 1 a 7) ; impairs en bas, pairs en haut
{
    return k % 2 ? R (X0 + KW * 0.5f + G * 0.5f + (float) (k / 2) * (KW + G), 465, KW, 300) : R (X0 + (float) (k / 2) * (KW + G), 785, KW, 880);
}
inline R fn (int i) { return { X0 + (float) i * (FW + G), 115, FW, 320 }; }
const R screen { 114, 114, 1042, 492 }, wheel { 1020, 1000, 140, 580 }, stickBox { 250, 1025, 500, 500 }, keysBox { 1200, 100, 1520, 1600 };
constexpr float jx = 500, jy = 1275, jr = 242;
constexpr float sx = 120, sy = 115, sk = 0.831f;       // ecran : 1240 x 590 unites
}
