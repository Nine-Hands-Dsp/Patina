#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Layout.h"
#include "NHKnob.h"
#include "NineHandsMenu.h"
#include "NineHandsWindow.h"

//==============================================================================
// Module eteint : voile hachure par-dessus la carte (et ses potards). Un clic le rallume, comme .
class PatinaHatch : public juce::Component
{
public:
    std::function<void()> onClick;
    float amount = 0.0f;                     // 0 = invisible, 1 = module eteint
    void paint (juce::Graphics&) override;
    bool hitTest (int, int) override { return amount > 0.5f; }
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onClick) onClick(); }
};

//==============================================================================
// PATINA (NINE HANDS | DSP) : fond 2880 x 1950 px (repere 960 x 650 unites, Layout.h).
// L'editeur dessine par-dessus le fond : arcs de valeur (lumineux, doses par Glow), curseurs, boutons, selecteurs,
// afficheurs animes, voyants, pastille presets / ligne d'etat, MAGNITUDE ; composants : potards nh::Knob, voiles.
//==============================================================================
class PatinaEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit PatinaEditor (PatinaProcessor&);
    ~PatinaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr float baseW = layout::frameW, baseH = layout::frameH;
    static constexpr int numSizes = 3;
    static int sizeHeight (int idx);
    void setWindowHeight (int h);
    // outil de rendu (captures)
    void forceRenderScale (float sc);
    void settleForCapture();
    void setGlowPercent (int pc);
    void flash (const juce::String& text, double seconds = 2.5);
    juce::PopupMenu buildContextMenu (int learnIdx = -1);
    void addPresetItemsForTest (juce::PopupMenu& m) { addPresetItems (m); }

private:
    void timerCallback() override;
    void visibilityChanged() override;
    void useSoftwareRenderer();
    float physicalScale() const;
    void askRepaint (juce::Rectangle<float> unitsRect);
    void rebuildCaches (float sc = 0.0f);
    float k() const { return (float) getHeight() / baseH; }
    juce::Point<float> toUnits (juce::Point<float> p) const { return p / k(); }

    // ---- cibles de la souris
    enum class T { none, button, selPrev, selNext, selName, hslider, vLo, vHi, vBand, digCut, flux, modeTop, modeBot,
                   eqLed, cutLo, cutHi, cutBand, magnitude, led, pillPrev, pillName, pillNext, pillSave, menu };
    struct Hit { T t = T::none; int i = -1; bool operator== (const Hit& o) const { return t == o.t && i == o.i; } };
    Hit hitAt (juce::Point<float> u) const;
    juce::Rectangle<float> areaFor (int specIndex) const;
    juce::Rectangle<float> hoverArea (const Hit& h) const;
    bool keyPressed (const juce::KeyPress&) override;
    int paramIndexFor (const Hit& h) const;          // reglage vise (pour le MIDI Learn / la ligne d'etat)
    juce::String paramIdFor (const Hit& h) const;

    float norm (const juce::String& id) const;
    float plain (const juce::String& id) const { return proc.rawValue (id.toRawUTF8()); }
    void setNorm (const juce::String& id, float v, bool gesture);
    void setPlain (const juce::String& id, float v);
    void toggle (const juce::String& id) { setPlain (id, plain (id) > 0.5f ? 0.0f : 1.0f); }
    void stepChoice (const juce::String& id, int delta, int count);
    void showChoiceMenu (const juce::String& id, int count, juce::Point<float> where);

    juce::String presetLine() const;
    void stepPreset (int delta);
    void showPresetMenu (juce::Point<float> where);
    void showContextMenu (int learnIdx = -1);
    void askUserPresetName (const juce::String& suggestion);
    void askValue (int specIndex);
    void addPresetItems (juce::PopupMenu& m);
    bool handlePresetResult (int r);
    void doUndo (bool redo);
    struct PresetRef { bool user; int index; juce::String name; };
    std::vector<PresetRef> allPresets();

    // ---- dessin
    void drawArcs (juce::Graphics&);
    void drawControls (juce::Graphics&);
    void drawDisplays (juce::Graphics&);
    void drawHeader (juce::Graphics&);
    void drawMaster (juce::Graphics&);
    void glowStroke (juce::Graphics&, const juce::Path&, juce::Colour, float width, float glowAmt);

    PatinaProcessor& proc;
    NineHandsMenu::MenuLnf menuLnf;
    NineHandsWindow::HostLock hostLock;
    juce::Typeface::Ptr mediumFace, boldFace, regularFace;

    juce::Image background, bgScaled;
    std::vector<std::unique_ptr<nh::Knob>> knobs;     // layout::knobs puis layout::big
    std::vector<int> knobSpec;                        // index du reglage de chaque potard
    std::unique_ptr<PatinaHatch> hatch[6];
    int cacheW = 0, cacheH = 0;
    float cacheScale = 0.0f, forcedScale = 0.0f;
    int resizeSettle = 0;
    void* lastPeer = nullptr;
    double lastPaintMs = 0.0, repaintAskedMs = 0.0, lastScaleCheckMs = 0.0, lastRendererCheckMs = 0.0, lastGlowCheckMs = 0.0;

    // etat affiche
    float glow = 1.0f;
    float ledLevel[6] {}, hatchLevel[6] {};
    double animPhase = 0.0;
    Hit hover, drag;
    float dragGrab = 0.0f;           // ecart entre le clic et la poignee (curseurs)
    float dragBandLo = 0, dragBandHi = 0;
    juce::String statusText, presetText;
    double statusUntil = 0.0;
    float statusAlpha = 0.0f;
    std::vector<float> lastVals;
    int lastPresetCounter = 0;
    juce::String dStatusText, dPresetText;
    float dStatus = -1.0f;
    std::vector<float> dVals;

    std::unique_ptr<juce::AlertWindow> nameDialog, valueDialog;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatinaEditor)
};
