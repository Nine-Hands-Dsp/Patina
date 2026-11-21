#pragma once
#include <juce_graphics/juce_graphics.h>

// PATINA - reperes de l'interface (unites du plugin, fond 2880 x 1950 px = 960 x 650 unites).
// Fichier genere par tools/make_layout.py a partir de tools/layout.json (tools/make_art.py --static).
namespace layout
{
    constexpr float frameW = 960.0f, frameH = 650.0f;
    struct Knob { const char* id; float x, y, r; juce::uint32 acc; bool master; };
    struct Button { const char* id; float x, y, r; juce::uint32 acc; bool text; };
    struct Selector { const char* id; float x, y, w, h; juce::uint32 acc; };
    struct HSlider { const char* id; float x0, x1, y0, y1; juce::uint32 acc; bool fill; };
    struct VSlider { const char* id; float x, y0, y1; juce::uint32 acc; bool cut; float cutY; };
    struct Flux { const char* id; float x0, x1, y; juce::uint32 acc; };
    struct Card { float x, y, w, h; juce::uint32 acc; };
    struct Big { const char* id; float x, y, ledX, ledY; juce::uint32 acc; };
    struct Display { float x, y; juce::uint32 acc; };
    struct Modes { const char* id; float x, y, w, h; const char* icon0; const char* icon1; };
    const Knob knobs[16] {
        { "noiseTone", 49.00f, 227.00f, 17.00f, 0xfff8502a, false },
        { "noiseFollow", 49.00f, 304.00f, 17.00f, 0xfff8502a, false },
        { "noiseDuck", 116.00f, 304.00f, 17.00f, 0xfff8502a, false },
        { "wowRate", 208.20f, 227.00f, 17.00f, 0xfffeb124, false },
        { "flutterRate", 275.20f, 227.00f, 17.00f, 0xfffeb124, false },
        { "wobMix", 275.20f, 304.00f, 17.00f, 0xfffeb124, false },
        { "distMix", 434.40f, 266.00f, 17.00f, 0xfff6f794, false },
        { "digSmooth", 593.60f, 227.00f, 17.00f, 0xfff4f3d6, false },
        { "digMix", 593.60f, 304.00f, 17.00f, 0xfff4f3d6, false },
        { "spacePredelay", 752.80f, 227.00f, 17.00f, 0xffa4ebd3, false },
        { "magRate", 912.00f, 227.00f, 17.00f, 0xffdde7fb, false },
        { "magDropouts", 878.00f, 304.00f, 17.00f, 0xffdde7fb, false },
        { "inputGain", 96.00f, 601.00f, 15.00f, 0xffaec2e2, true },
        { "tone", 566.00f, 601.00f, 15.00f, 0xffaec2e2, true },
        { "width", 790.00f, 601.00f, 15.00f, 0xffaec2e2, true },
        { "outputGain", 890.00f, 601.00f, 15.00f, 0xffaec2e2, true },
    };
    const Button buttons[4] {
        { "noisePost", 116.00f, 227.00f, 18.00f, 0xfff8502a, true },
        { "wobStereo", 208.20f, 304.00f, 18.00f, 0xfffeb124, false },
        { "spaceStereo", 752.80f, 304.00f, 18.00f, 0xffa4ebd3, false },
        { "magStereo", 845.00f, 227.00f, 18.00f, 0xffdde7fb, false },
    };
    const Selector selectors[2] {
        { "noiseType", 82.00f, 140.00f, 130.00f, 27.00f, 0xfff8502a },
        { "distType", 400.40f, 140.00f, 130.00f, 27.00f, 0xfff6f794 },
    };
    const HSlider hsliders[4] {
        { "wobBalance", 182.20f, 300.20f, 147.00f, 159.00f, 0xfffeb124, false },
        { "digBalance", 500.60f, 618.60f, 147.00f, 159.00f, 0xfff4f3d6, false },
        { "spaceDecay", 659.80f, 777.80f, 147.00f, 159.00f, 0xffa4ebd3, true },
        { "magBalance", 819.00f, 937.00f, 147.00f, 159.00f, 0xffdde7fb, false },
    };
    const VSlider vsliders[3] {
        { "dist", 367.40f, 207.00f, 317.00f, 0xfff6f794, false, 337.00f },
        { "dig", 526.60f, 205.00f, 297.00f, 0xfff4f3d6, true, 317.00f },
        { "space", 685.80f, 205.00f, 317.00f, 0xffa4ebd3, false, 337.00f },
    };
    const Flux flux[6] {
        { "noiseFlux", 50.00f, 114.00f, 372.00f, 0xfff8502a },
        { "wobFlux", 209.20f, 273.20f, 372.00f, 0xfffeb124 },
        { "distFlux", 368.40f, 432.40f, 372.00f, 0xfff6f794 },
        { "digFlux", 527.60f, 591.60f, 372.00f, 0xfff4f3d6 },
        { "spaceFlux", 686.80f, 750.80f, 372.00f, 0xffa4ebd3 },
        { "magFlux", 846.00f, 910.00f, 372.00f, 0xffdde7fb },
    };
    const Card cards[6] {
        { 6.00f, 128.00f, 152.00f, 280.00f, 0xfff8502a },
        { 165.20f, 128.00f, 152.00f, 280.00f, 0xfffeb124 },
        { 324.40f, 128.00f, 152.00f, 280.00f, 0xfff6f794 },
        { 483.60f, 128.00f, 152.00f, 280.00f, 0xfff4f3d6 },
        { 642.80f, 128.00f, 152.00f, 280.00f, 0xffa4ebd3 },
        { 802.00f, 128.00f, 152.00f, 280.00f, 0xffdde7fb },
    };
    const Big big[6] {
        { "noise", 82.00f, 476.00f, 18.00f, 428.00f, 0xfff8502a },
        { "wobble", 241.20f, 476.00f, 177.20f, 428.00f, 0xfffeb124 },
        { "distort", 400.40f, 476.00f, 336.40f, 428.00f, 0xfff6f794 },
        { "digital", 559.60f, 476.00f, 495.60f, 428.00f, 0xfff4f3d6 },
        { "space", 718.80f, 476.00f, 654.80f, 428.00f, 0xffa4ebd3 },
        { "magnetic", 878.00f, 476.00f, 814.00f, 428.00f, 0xffdde7fb },
    };
    const Display displays[6] {
        { 82.00f, 89.00f, 0xfff8502a },
        { 241.20f, 89.00f, 0xfffeb124 },
        { 400.40f, 89.00f, 0xfff6f794 },
        { 559.60f, 89.00f, 0xfff4f3d6 },
        { 718.80f, 89.00f, 0xffa4ebd3 },
        { 878.00f, 89.00f, 0xffdde7fb },
    };
    const Modes modes[3] {
        { "lowHard", 232.00f, 582.00f, 30.00f, 18.00f, "M6.0,13.0 Q11.0,5.0 24.0,5.0", "M6.0,13.0 C9.0,5.0 11.0,6.0 15.0,9.0 S20.0,10.0 24.0,10.0" },
        { "highHard", 466.00f, 582.00f, 30.00f, 18.00f, "M6.0,5.0 Q19.0,5.0 24.0,13.0", "M6.0,6.0 L18.0,6.0 L24.0,13.0" },
        { "toneMid", 600.00f, 582.00f, 30.00f, 18.00f, "M6.0,13.0 C13.0,13.0 17.0,5.0 24.0,5.0", "M6.0,12.0 Q15.0,3.0 24.0,12.0" },
    };
    const juce::Rectangle<float> eqLed { 174.0f, 576.0f, 14.0f, 14.0f };
    constexpr float cutX0 = 285.00f, cutX1 = 447.00f, cutY = 601.00f;
    constexpr float magX0 = 706.00f, magX1 = 904.00f, magY = 19.00f;
    const juce::Rectangle<float> pill { 345.0f, 11.0f, 290.0f, 28.0f };
    const juce::Rectangle<float> menuBtn { 925.0f, 10.0f, 28.0f, 30.0f };
    constexpr float bigKnobD = 76.0f, bigArcR = 40.5f;
}
