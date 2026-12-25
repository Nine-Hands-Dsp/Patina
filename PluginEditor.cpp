#include "PluginEditor.h"
#include "BinaryData.h"
#include "WigaWindowSize.h"
#include "NineHandsGlow.h"

using namespace juce;

namespace
{
    const Colour pillInk (0xffefe8d6), statusInk (0xfff4eee0);
    const Colour menuAccent (0xfff8502a);            // rouge-orange du module NOISE
    const Colour eqCol (0xffaec2e2);
    const char* const bigIds[6]  = { "noise", "wobble", "distort", "digital", "space", "magnetic" };
    const char* const onIds[6]   = { "noiseOn", "wobbleOn", "distortOn", "digitalOn", "spaceOn", "magneticOn" };
    const char* const bigNames[6] = { "NOISE", "WOBBLE", "DISTORT", "DIGITAL", "SPACE", "MAGNETIC" };
    const uint32 bigArcCol[6] = { 0xfff8502a, 0xfffeb124, 0xfff6f794, 0xffe6e0a6, 0xffa4ebd3, 0xffbcd0f6 };

    Point<float> polar (Point<float> c, float r, float deg)
    {
        const float a = degreesToRadians (deg);
        return { c.x + r * std::sin (a), c.y - r * std::cos (a) };
    }
    Path arcPath (Point<float> c, float r, float a0, float a1)
    {
        Path p; p.addCentredArc (c.x, c.y, r, r, 0.0f, degreesToRadians (a0), degreesToRadians (a1), true);
        return p;
    }
    // reglages des curseurs verticaux FOCUS (bas, haut)
    void vIds (const String& id, String& lo, String& hi)
    {
        if (id == "dist") { lo = "distLo"; hi = "distHi"; }
        else if (id == "dig") { lo = "digLo"; hi = "digHi"; }
        else { lo = "spaceLo"; hi = "spaceHi"; }
    }
}

static Image png (const void* d, int n) { return ImageCache::getFromMemory (d, n); }

//==============================================================================
void PatinaHatch::paint (Graphics& g)
{
    if (amount <= 0.003f) return;
    const auto r = getLocalBounds().toFloat();
    Path card; card.addRoundedRectangle (r, 11.0f * (float) getHeight() / 280.0f);
    g.reduceClipRegion (card);
    g.setColour (Colour (0xff120f11).withAlpha (0.72f * amount));
    g.fillRect (r);
    g.setColour (Colours::white.withAlpha (0.045f * amount));
    const float step = (float) getHeight() / 28.0f;
    for (float x = -r.getHeight(); x < r.getWidth(); x += step)
        g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), step * 0.35f);
}

//==============================================================================
PatinaEditor::PatinaEditor (PatinaProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    background  = png (BinaryData::background_jpg, BinaryData::background_jpgSize);
    mediumFace  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
    boldFace    = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    regularFace = Typeface::createSystemTypefaceFor (BinaryData::PoppinsRegular_ttf, BinaryData::PoppinsRegular_ttfSize);
    menuLnf.f = { regularFace, mediumFace, boldFace };
    glow = (float) NineHandsGlow::percent (JucePlugin_Name) / 100.0f;

    // potards : calques (lumiere en haut a gauche a 45 deg) ; tout tourne ensemble, net
    nh::Knob::Layers small, big;
    small.shadow    = png (BinaryData::knob_small_shadow_png, BinaryData::knob_small_shadow_pngSize);
    small.cap       = png (BinaryData::knob_small_cap_png, BinaryData::knob_small_cap_pngSize);
    small.marker    = png (BinaryData::knob_small_marker_png, BinaryData::knob_small_marker_pngSize);
    small.highlight = png (BinaryData::knob_small_highlight_png, BinaryData::knob_small_highlight_pngSize);
    big.shadow      = png (BinaryData::knob_big_shadow_png, BinaryData::knob_big_shadow_pngSize);
    big.cap         = png (BinaryData::knob_big_cap_png, BinaryData::knob_big_cap_pngSize);
    big.marker      = png (BinaryData::knob_big_marker_png, BinaryData::knob_big_marker_pngSize);
    big.highlight   = png (BinaryData::knob_big_highlight_png, BinaryData::knob_big_highlight_pngSize);
    nh::Knob::Style ks;
    ks.shadowOffset = { 0.06f, 0.06f };
    ks.blurMax = 0.0f;                   // plus de flou de mouvement sur les potards
    for (const auto& kn : layout::knobs)
    {
        auto* prm = proc.apvts.getParameter (kn.id);
        knobs.push_back (std::make_unique<nh::Knob> (*prm, small, ks));
        knobSpec.push_back (PatinaProcessor::specIndex (kn.id));
    }
    nh::Knob::Style bs = ks; bs.shadowOffset = { 0.055f, 0.055f }; bs.dragPixels = 300.0f;
    for (const auto& bk : layout::big)
    {
        knobs.push_back (std::make_unique<nh::Knob> (*proc.apvts.getParameter (bk.id), big, bs));
        knobSpec.push_back (PatinaProcessor::specIndex (bk.id));
    }
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int si = knobSpec[i];
        knobs[i]->onRightClick = [this, si] (const MouseEvent&) { showContextMenu (si); };
        addAndMakeVisible (*knobs[i]);
    }
    for (int m = 0; m < 6; ++m)
    {
        hatch[m] = std::make_unique<PatinaHatch>();
        hatch[m]->onClick = [this, m] { setPlain (onIds[m], 1.0f); };
        addAndMakeVisible (*hatch[m]);
        ledLevel[m] = hatchLevel[m] = plain (onIds[m]) > 0.5f ? 1.0f : 0.0f;
        hatchLevel[m] = 1.0f - ledLevel[m];
        hatch[m]->amount = hatchLevel[m];
    }

    // taille : 960 x 650 par defaut (« 60 % ») = taille minimale, proportions bloquees, jusqu'a 150 %
    const double aspect = (double) baseW / (double) baseH;
    const int h0 = sizeHeight (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiSizeIdx.load(), numSizes));
    setResizable (true, true);
    setResizeLimits (roundToInt (pui::heightDefault * aspect), pui::heightDefault, roundToInt (pui::heightMax * aspect), pui::heightMax);
    getConstrainer()->setFixedAspectRatio (aspect);
    hostLock.setLimits (roundToInt (pui::heightDefault * aspect), pui::heightDefault, roundToInt (pui::heightMax * aspect), pui::heightMax);
    setOpaque (true);
    setSize (roundToInt (h0 * aspect), h0);
    rebuildCaches();

    const int n = PatinaProcessor::numSpecs();
    lastVals.resize ((size_t) n); dVals.assign ((size_t) n, -1.0e9f);
    for (int i = 0; i < n; ++i) lastVals[(size_t) i] = proc.rawValue (PatinaProcessor::spec (i).id);
    lastPresetCounter = proc.presetCounter.load();
    presetText = presetLine();
    startTimerHz (30);
}

PatinaEditor::~PatinaEditor()
{
    PopupMenu::dismissAllActiveMenus();
    stopTimer();
}

//==============================================================================
// Anti-gel v2
void PatinaEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if (peer != lastPeer) { lastPeer = peer; repaint(); }
   #if JUCE_WINDOWS
    if (peer != nullptr)
    {
        int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
        if (sw < 0) sw = 0;
        if (peer->getCurrentRenderingEngine() != sw) peer->setCurrentRenderingEngine (sw);
    }
   #endif
}

void PatinaEditor::parentHierarchyChanged() { useSoftwareRenderer(); hostLock.track (*this); }
void PatinaEditor::visibilityChanged()      { useSoftwareRenderer(); if (isShowing()) repaint(); }

float PatinaEditor::physicalScale() const
{
    if (forcedScale > 0.0f) return forcedScale;
    return jlimit (1.0f, 4.0f, (float) Component::getApproximateScaleFactorForComponent (this));
}

void PatinaEditor::forceRenderScale (float sc) { forcedScale = sc; rebuildCaches (sc); }

void PatinaEditor::askRepaint (Rectangle<float> u)
{
    if (u.isEmpty()) return;
    if (repaintAskedMs <= 0.0) repaintAskedMs = Time::getMillisecondCounterHiRes();
    repaint (u.transformedBy (AffineTransform::scale (k())).getSmallestIntegerContainer().expanded (2));
}

void PatinaEditor::resized()
{
    const float s = k();
    auto place = [s] (Component& c, Point<float> centre, float sizeUnits)
    {
        c.setBounds (Rectangle<float> (sizeUnits * s, sizeUnits * s).withCentre (centre * s).getSmallestIntegerContainer());
    };
    size_t i = 0;
    for (const auto& kn : layout::knobs)
    {
        const float body = kn.master ? kn.r * 2.0f : (kn.r - 4.2f) * 2.0f;
        place (*knobs[i++], { kn.x, kn.y }, body * 1.44f);
    }
    for (const auto& bk : layout::big) place (*knobs[i++], { bk.x, bk.y }, layout::bigKnobD * 1.44f);
    for (int m = 0; m < 6; ++m)
    {
        const auto& c = layout::cards[m];
        hatch[m]->setBounds (Rectangle<float> (c.x, c.y, c.w, c.h).transformedBy (AffineTransform::scale (s)).getSmallestIntegerContainer());
    }
    resizeSettle = 4;                    // jamais de setSize ici
}

int PatinaEditor::sizeHeight (int idx)
{
    const int h[numSizes] = { pui::heightDefault, pui::height75, pui::height100 };
    return h[jlimit (0, numSizes - 1, idx)];
}

void PatinaEditor::setWindowHeight (int h)
{
    h = jlimit (pui::heightDefault, pui::heightMax, h);
    setSize (roundToInt ((double) h * baseW / baseH), h);
    hostLock.enforce();
}

void PatinaEditor::rebuildCaches (float sc)
{
    if (sc <= 0.0f) sc = cacheScale > 0.0f ? cacheScale : physicalScale();
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    if (w == cacheW && h == cacheH && std::abs (sc - cacheScale) < 0.01f && bgScaled.isValid()) return;
    cacheW = w; cacheH = h; cacheScale = sc;
    const int pw = roundToInt ((float) w * sc), ph = roundToInt ((float) h * sc);
    bgScaled = (pw >= background.getWidth()) ? background : background.rescaled (pw, ph, Graphics::highResamplingQuality);
    repaint();
}

void PatinaEditor::setGlowPercent (int pc)
{
    NineHandsGlow::setPercent (JucePlugin_Name, pc);
    glow = (float) jlimit (25, 100, pc) / 100.0f;
    repaint();
}

void PatinaEditor::settleForCapture()
{
    for (int m = 0; m < 6; ++m)
    {
        ledLevel[m] = plain (onIds[m]) > 0.5f ? 1.0f : 0.0f;
        hatchLevel[m] = 1.0f - ledLevel[m]; hatch[m]->amount = hatchLevel[m]; hatch[m]->repaint();
    }
    presetText = presetLine();
    statusAlpha = Time::getMillisecondCounterHiRes() < statusUntil ? 1.0f : 0.0f;
    for (auto& kn : knobs) kn->repaint();
    repaint();
}

//==============================================================================
float PatinaEditor::norm (const String& id) const
{
    if (auto* p = proc.apvts.getParameter (id)) return p->getValue();
    return 0.0f;
}

void PatinaEditor::setNorm (const String& id, float v, bool gesture)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        v = jlimit (0.0f, 1.0f, v);
        if (gesture) p->setValueNotifyingHost (v);
        else { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
    }
}

void PatinaEditor::setPlain (const String& id, float v) { proc.setParam (id, v); }

void PatinaEditor::stepChoice (const String& id, int delta, int count)
{
    const int cur = roundToInt (plain (id));
    setPlain (id, (float) ((cur + delta + count) % count));
}

void PatinaEditor::showChoiceMenu (const String& id, int count, Point<float> where)
{
    PopupMenu m;
    m.setLookAndFeel (&menuLnf);
    const int si = PatinaProcessor::specIndex (id);
    const int cur = roundToInt (plain (id));
    NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoKnob, menuAccent, PatinaProcessor::spec (si).name, PatinaProcessor::valueText (si, (float) cur));
    for (int i = 0; i < count; ++i)
        NineHandsMenu::addItem (m, 1 + i, PatinaProcessor::valueText (si, (float) i), NineHandsMenu::icoDot, true, i == cur);
    const auto pt = localPointToGlobal ((where * k()).toInt());
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea ({ pt.x, pt.y, 1, 1 }),
        [safe = Component::SafePointer<PatinaEditor> (this), id] (int r)
        {
            if (safe != nullptr && r > 0) safe->setPlain (id, (float) (r - 1));
        });
}

String PatinaEditor::presetLine() const
{
    const auto n = proc.presetName.isNotEmpty() ? proc.presetName : String ("Untitled");
    return proc.presetDirty.load() ? n + " *" : n;
}

void PatinaEditor::flash (const String& t, double seconds)
{
    statusText = t;
    statusUntil = Time::getMillisecondCounterHiRes() + seconds * 1000.0;
}

//==============================================================================
// zone (unites) a redessiner quand le reglage i change ; vide = toute la fenetre
Rectangle<float> PatinaEditor::areaFor (int i) const
{
    using namespace layout;
    const String id (PatinaProcessor::spec (i).id);
    auto circle = [] (float x, float y, float r) { return Rectangle<float> (2 * r, 2 * r).withCentre ({ x, y }); };
    for (const auto& kn : layout::knobs) if (id == kn.id) return circle (kn.x, kn.y, kn.r + 12.0f);
    for (const auto& bk : layout::big) if (id == bk.id) return circle (bk.x, bk.y, bigArcR + 12.0f);
    for (const auto& b : buttons) if (id == b.id) return circle (b.x, b.y, b.r + 8.0f);
    for (const auto& se : selectors) if (id == se.id) return Rectangle<float> (se.x - se.w * 0.5f, se.y, se.w, se.h).expanded (4.0f);
    for (const auto& h : hsliders) if (id == h.id) return Rectangle<float> (h.x0, h.y0, h.x1 - h.x0, h.y1 - h.y0).expanded (8.0f, 6.0f);
    for (const auto& vs : vsliders)
    {
        String lo, hi; vIds (vs.id, lo, hi);
        if (id == lo || id == hi || (vs.cut && id == "digCut"))
            return Rectangle<float> (vs.x - 18.0f, vs.y0 - 10.0f, 36.0f, (vs.cut ? vs.cutY + 10.0f : vs.y1 + 10.0f) - vs.y0 + 10.0f);
    }
    for (const auto& f : flux) if (id == f.id) return Rectangle<float> (f.x0 - 6.0f, f.y - 9.0f, f.x1 - f.x0 + 12.0f, 18.0f);
    for (const auto& md : modes) if (id == md.id) return Rectangle<float> (md.x, md.y, md.w, 2.0f * md.h + 1.0f).expanded (3.0f);
    if (id == "lowCut" || id == "highCut") return Rectangle<float> (cutX0 - 10.0f, cutY - 18.0f, cutX1 - cutX0 + 20.0f, 36.0f);
    if (id == "magnitude") return Rectangle<float> (magX0 - 14.0f, 0.0f, magX1 - magX0 + 28.0f, 40.0f);
    return {};                           // interrupteurs des modules, EQ : toute la fenetre
}

//==============================================================================
void PatinaEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (getPeer() != lastPeer || now - lastRendererCheckMs > 1000.0) { lastRendererCheckMs = now; useSoftwareRenderer(); }
    hostLock.track (*this);
    if (resizeSettle > 0 && --resizeSettle == 0) rebuildCaches();
    else if (resizeSettle == 0 && now - lastScaleCheckMs > 250.0)
    {
        lastScaleCheckMs = now;
        const float sc = physicalScale();
        if (std::abs (sc - cacheScale) > 0.01f) rebuildCaches (sc);
    }
    if (repaintAskedMs > 0.0 && isShowing() && now - repaintAskedMs > 1500.0 && lastPaintMs < repaintAskedMs)
    {
        repaintAskedMs = 0.0; lastPeer = nullptr;
        useSoftwareRenderer(); repaint();
    }
    if (now - lastGlowCheckMs > 3000.0) { lastGlowCheckMs = now; glow = (float) NineHandsGlow::percent (JucePlugin_Name) / 100.0f; }

    // ---- reglages qui changent -> ligne d'etat (pas au chargement d'un preset)
    const int pc = proc.presetCounter.load();
    const bool presetLoaded = pc != lastPresetCounter;
    lastPresetCounter = pc;
    bool fullRepaint = presetLoaded;
    Rectangle<float> dirtyArea;
    for (int i = 0; i < PatinaProcessor::numSpecs(); ++i)
    {
        const float v = proc.rawValue (PatinaProcessor::spec (i).id);
        if (std::abs (v - lastVals[(size_t) i]) > 1.0e-5f)
        {
            if (! presetLoaded)
            {
                flash (String (PatinaProcessor::spec (i).name) + "  " + PatinaProcessor::valueText (i, v));
                proc.presetDirty = true;
            }
            lastVals[(size_t) i] = v;
            const auto r = areaFor (i);                      // seule la zone du reglage est redessinee
            if (r.isEmpty()) fullRepaint = true;
            else dirtyArea = dirtyArea.isEmpty() ? r : dirtyArea.getUnion (r);
        }
    }
    if (const int lt = proc.learnTarget.load(); lt >= 0)
        flash ("MIDI LEARN  " + String (PatinaProcessor::spec (lt).name), 0.25);
    if (const int learned = proc.lastLearned.exchange (-1); learned >= 0)
        flash (String (PatinaProcessor::spec (learned).name) + " = CC " + String (proc.ccMap[learned].load()));

    const float st = now < statusUntil ? 1.0f : 0.0f;
    statusAlpha += (st - statusAlpha) * (st > statusAlpha ? 0.45f : 0.30f);
    if (statusAlpha < 0.005f) statusAlpha = 0.0f;
    if (statusAlpha > 0.995f) statusAlpha = 1.0f;
    presetText = presetLine();

    // ---- voyants des modules et voiles
    bool ledsMoving = false;
    for (int m = 0; m < 6; ++m)
    {
        const float on = plain (onIds[m]) > 0.5f ? 1.0f : 0.0f;
        auto ease = [] (float& v, float t) { v += (t - v) * (t > v ? 0.45f : 0.28f); if (std::abs (t - v) < 0.003f) v = t; };
        const float l0 = ledLevel[m], h0 = hatchLevel[m];
        ease (ledLevel[m], on); ease (hatchLevel[m], 1.0f - on);
        if (l0 != ledLevel[m] || h0 != hatchLevel[m]) ledsMoving = true;
        if (std::abs (hatch[m]->amount - hatchLevel[m]) > 0.002f) { hatch[m]->amount = hatchLevel[m]; hatch[m]->repaint(); }
    }

    // --- afficheurs animes (bandeau du haut) : toujours en mouvement, comme
    animPhase += 1.0 / 30.0;
    askRepaint ({ 0.0f, 50.0f, baseW, 76.0f });

    if (fullRepaint || ledsMoving) askRepaint ({ 0.0f, 0.0f, baseW, baseH });
    else if (! dirtyArea.isEmpty()) askRepaint (dirtyArea);
    if (std::abs (dStatus - statusAlpha) > 0.003f || statusText != dStatusText || presetText != dPresetText)
    {
        dStatus = statusAlpha; dStatusText = statusText; dPresetText = presetText;
        askRepaint (layout::pill.expanded (3.0f));
    }
}

//==============================================================================
void PatinaEditor::paint (Graphics& g)
{
    lastPaintMs = Time::getMillisecondCounterHiRes();
    repaintAskedMs = 0.0;
    g.fillAll (Colour (0xff1c181b));
    const Image& bg = bgScaled.isValid() ? bgScaled : background;
    g.setImageResamplingQuality (&bg == &background ? Graphics::highResamplingQuality : Graphics::lowResamplingQuality);
    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat());

    g.addTransform (AffineTransform::scale (k()));
    drawDisplays (g);
    drawArcs (g);
    drawControls (g);
    drawMaster (g);
    drawHeader (g);
}

void PatinaEditor::glowStroke (Graphics& g, const Path& p, Colour c, float width, float glowAmt)
{
    if (glowAmt > 0.0f)
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (c.withAlpha (0.07f * glowAmt));
            g.strokePath (p, PathStrokeType (width + (float) i * 2.2f, PathStrokeType::curved, PathStrokeType::butt));
        }
    g.setColour (c);
    g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::butt));
}

void PatinaEditor::drawArcs (Graphics& g)
{
    // petits potards des modules et du bas
    for (const auto& kn : layout::knobs)
    {
        const float v = norm (kn.id);
        const float a = -135.0f + 270.0f * v;
        const Point<float> c (kn.x, kn.y);
        if (v < 0.002f) continue;
        if (kn.master)
        {
            const auto p = arcPath (c, kn.r + 4.5f, -135.0f, a);
            glowStroke (g, p, Colour (kn.acc), 2.2f, 0.6f * glow);
        }
        else
        {
            const auto p = arcPath (c, kn.r, -135.0f, a);
            glowStroke (g, p, Colour (kn.acc), 5.6f, glow);
            g.setColour (Colours::white.withAlpha (0.25f));
            g.strokePath (arcPath (c, kn.r + 2.4f, -135.0f, a), PathStrokeType (0.8f));
        }
    }
    // gros potards
    for (int i = 0; i < 6; ++i)
    {
        const auto& bk = layout::big[i];
        const float v = norm (bk.id);
        if (v < 0.002f) continue;
        const float a = -135.0f + 270.0f * v;
        const auto p = arcPath ({ bk.x, bk.y }, layout::bigArcR, -135.0f, a);
        const Colour col (bigArcCol[i]);
        glowStroke (g, p, col.withMultipliedAlpha (0.35f + 0.65f * ledLevel[i]), 4.2f, glow * ledLevel[i]);
        g.setColour (Colours::white.withAlpha (0.6f * (0.3f + 0.7f * ledLevel[i])));
        g.strokePath (p, PathStrokeType (1.4f));
    }
    // voyants des modules
    for (int i = 0; i < 6; ++i)
    {
        const auto& bk = layout::big[i];
        const float l = ledLevel[i];
        if (l <= 0.003f) continue;
        const Point<float> c (bk.ledX, bk.ledY);
        const Colour col (bk.acc);
        for (int r = 4; r >= 1; --r)
        {
            g.setColour (col.withAlpha (0.08f * glow * l));
            g.fillEllipse (Rectangle<float> (2.0f * (5.3f + r * 1.8f), 2.0f * (5.3f + r * 1.8f)).withCentre (c));
        }
        g.setColour (col.withAlpha (l));
        g.fillEllipse (Rectangle<float> (10.6f, 10.6f).withCentre (c));
        g.setColour (Colours::white.withAlpha (0.75f * l));
        g.fillEllipse (Rectangle<float> (3.2f, 3.2f).withCentre (c - Point<float> (1.4f, 1.4f)));
    }
}

void PatinaEditor::drawControls (Graphics& g)
{
    const Font lab (FontOptions (boldFace).withHeight (10.6f));
    // boutons ronds (POST, STEREO)
    for (const auto& b : layout::buttons)
    {
        const bool on = plain (b.id) > 0.5f;
        const Point<float> c (b.x, b.y);
        const auto disc = Rectangle<float> (2 * b.r, 2 * b.r).withCentre (c);
        const Colour acc (b.acc);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillEllipse (disc.translated (1.6f, 1.6f).expanded (0.6f));
        if (on)
        {
            for (int r = 3; r >= 1; --r) { g.setColour (acc.withAlpha (0.10f * glow)); g.fillEllipse (disc.expanded (r * 1.8f)); }
            g.setColour (acc); g.fillEllipse (disc);
        }
        else { g.setColour (Colour (0xff1d191b)); g.fillEllipse (disc); }
        ColourGradient sh (Colours::white.withAlpha (0.22f), disc.getX() + disc.getWidth() * 0.35f, disc.getY() + disc.getHeight() * 0.3f,
                           Colours::black.withAlpha (0.35f), disc.getRight(), disc.getBottom(), true);
        g.setGradientFill (sh); g.fillEllipse (disc);
        g.setColour (Colours::white.withAlpha (on ? 0.35f : 0.08f));
        g.drawEllipse (disc.reduced (1.6f), 1.0f);
        if (b.text)
        {
            g.setFont (Font (FontOptions (boldFace).withHeight (10.4f)));
            g.setColour (on ? Colour (0xfffff5ee) : acc.withAlpha (0.75f));
            g.drawText (on ? "POST" : "PRE", disc.toNearestInt(), Justification::centred, false);
        }
        else
        {
            const Colour ic = on ? Colours::white.withAlpha (0.95f) : acc.withAlpha (0.6f);
            g.setColour (ic);
            g.drawEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c - Point<float> (3.6f, 0.0f)), 1.4f);
            g.drawEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c + Point<float> (3.6f, 0.0f)), 1.4f);
        }
    }
    // selecteurs : texte
    for (const auto& s : layout::selectors)
    {
        const int si = PatinaProcessor::specIndex (s.id);
        g.setFont (Font (FontOptions (boldFace).withHeight (11.5f)));
        g.setColour (Colour (s.acc));
        const Rectangle<float> r (s.x - s.w * 0.5f + 26.0f, s.y, s.w - 52.0f, s.h);
        g.drawFittedText (PatinaProcessor::valueText (si, plain (s.id)), r.toNearestInt(), Justification::centred, 1, 0.7f);
        const bool hotL = hover.t == T::selPrev && String (layout::selectors[hover.i].id) == s.id;
        const bool hotR = hover.t == T::selNext && String (layout::selectors[hover.i].id) == s.id;
        Path tl, tr;
        const float ay = s.y + s.h * 0.5f, lx = s.x - s.w * 0.5f + 16.0f, rx = s.x + s.w * 0.5f - 16.0f;
        tl.addTriangle (lx - 3.0f, ay, lx + 1.0f, ay - 4.0f, lx + 1.0f, ay + 4.0f);
        tr.addTriangle (rx + 3.0f, ay, rx - 1.0f, ay - 4.0f, rx - 1.0f, ay + 4.0f);
        if (hotL) { g.setColour (Colour (s.acc)); g.fillPath (tl); }
        if (hotR) { g.setColour (Colour (s.acc)); g.fillPath (tr); }
    }
    // curseurs horizontaux (WOW / FLUTTER, RATE / BITS, DECAY, WEAR / FLUTTER)
    for (const auto& h : layout::hsliders)
    {
        const float v = norm (h.id);
        const float hx = h.x0 + (h.x1 - h.x0) * v;
        const Colour acc (h.acc);
        if (h.fill)
        {
            const Rectangle<float> f (h.x0, h.y0, hx - h.x0, h.y1 - h.y0);
            g.setColour (acc.withAlpha (0.85f)); g.fillRoundedRectangle (f, 2.0f);
            g.setColour (Colours::white.withAlpha (0.18f)); g.fillRoundedRectangle (f.withHeight (f.getHeight() * 0.5f), 2.0f);
        }
        const Rectangle<float> cap (hx - 2.6f, h.y0 - 2.0f, 5.2f, h.y1 - h.y0 + 4.0f);
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cap.translated (1.2f, 1.2f), 2.2f);
        g.setColour (acc); g.fillRoundedRectangle (cap, 2.2f);
        g.setColour (Colours::white.withAlpha (0.45f)); g.fillRoundedRectangle (cap.withWidth (2.2f), 1.0f);
    }
    // curseurs verticaux FOCUS (+ CUT de DIGITAL)
    for (const auto& vs : layout::vsliders)
    {
        String lo, hi; vIds (vs.id, lo, hi);
        const float nl = norm (lo), nhv = norm (hi);
        const float yLo = vs.y1 - (vs.y1 - vs.y0) * nl, yHi = vs.y1 - (vs.y1 - vs.y0) * nhv;
        const float a = jmin (yLo, yHi), b = jmax (yLo, yHi);
        const Colour acc (vs.acc);
        const Rectangle<float> f (vs.x - 4.5f, a, 9.0f, b - a);
        g.setColour (acc.withAlpha (0.92f)); g.fillRoundedRectangle (f, 1.5f);
        g.setColour (Colours::white.withAlpha (0.28f)); g.fillRoundedRectangle (f.withWidth (3.0f), 1.5f);
        Path th, tl;
        th.addTriangle (vs.x + 5.5f, yHi, vs.x + 11.5f, yHi - 4.0f, vs.x + 11.5f, yHi + 4.0f);
        tl.addTriangle (vs.x - 5.5f, yLo, vs.x - 11.5f, yLo - 4.0f, vs.x - 11.5f, yLo + 4.0f);
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillPath (th, AffineTransform::translation (1.0f, 1.0f)); g.fillPath (tl, AffineTransform::translation (1.0f, 1.0f));
        g.setColour (acc); g.fillPath (th); g.fillPath (tl);
        if (vs.cut)
        {
            const bool on = plain ("digCut") > 0.5f;
            const Rectangle<float> r (vs.x - 15.0f, vs.cutY - 7.0f, 30.0f, 14.0f);
            g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.translated (1.2f, 1.2f), 2.0f);
            g.setColour (on ? acc.withAlpha (0.88f) : Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 2.0f);
            g.setColour (acc); g.drawRoundedRectangle (r, 2.0f, 1.0f);
            g.setFont (Font (FontOptions (boldFace).withHeight (9.0f)));
            g.setColour (on ? Colour (0xff2a2722) : acc);
            g.drawText ("CUT", r.toNearestInt(), Justification::centred, false);
        }
    }
    // FLUX
    for (const auto& f : layout::flux)
    {
        const float v = norm (f.id);
        const float hx = f.x0 + (f.x1 - f.x0) * v;
        const Colour acc (f.acc);
        g.setColour (acc.withAlpha (0.85f)); g.fillRoundedRectangle ({ f.x0, f.y - 1.8f, hx - f.x0, 3.6f }, 1.8f);
        const Rectangle<float> cap (hx - 2.4f, f.y - 6.0f, 4.8f, 12.0f);
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cap.translated (1.2f, 1.2f), 2.0f);
        g.setColour (Colour (0xfff1ece0)); g.fillRoundedRectangle (cap, 2.0f);
    }
    ignoreUnused (lab);
}

void PatinaEditor::drawMaster (Graphics& g)
{
    // EQ (voyant)
    if (plain ("eqOn") > 0.5f)
    {
        const auto r = layout::eqLed;
        for (int i = 3; i >= 1; --i) { g.setColour (eqCol.withAlpha (0.12f * glow)); g.fillRoundedRectangle (r.expanded (i * 1.6f), 3.0f + i); }
        g.setColour (Colour (0xffcfe2ff)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Colours::white.withAlpha (0.55f)); g.fillRoundedRectangle (r.reduced (2.0f, 0.0f).withHeight (4.5f).translated (0.0f, 1.5f), 2.0f);
    }
    // boutons MODE
    for (const auto& md : layout::modes)
    {
        const bool bottom = plain (md.id) > 0.5f;
        for (int kk = 0; kk < 2; ++kk)
        {
            const bool on = (kk == 1) == bottom;
            const Rectangle<float> r (md.x, md.y + kk * (md.h + 1.0f), md.w, md.h);
            g.setColour (on ? Colour (0xff8e9ab0) : Colour (0xff38373c)); g.fillRoundedRectangle (r, 3.5f);
            ColourGradient sh (Colours::white.withAlpha (on ? 0.25f : 0.08f), r.getX(), r.getY(), Colours::black.withAlpha (0.25f), r.getX(), r.getBottom(), false);
            g.setGradientFill (sh); g.fillRoundedRectangle (r, 3.5f);
            Path ic = Drawable::parseSVGPath (kk == 0 ? md.icon0 : md.icon1);
            ic.applyTransform (AffineTransform::translation (r.getX(), r.getY()));
            g.setColour (on ? Colours::white : Colour (0xff76757b));
            g.strokePath (ic, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }
    // CUT (plage)
    {
        const float nl = norm ("lowCut"), nhv = norm ("highCut");
        const float xl = layout::cutX0 + (layout::cutX1 - layout::cutX0) * nl, xh = layout::cutX0 + (layout::cutX1 - layout::cutX0) * nhv;
        const float a = jmin (xl, xh), b = jmax (xl, xh), y = layout::cutY;
        const bool eq = plain ("eqOn") > 0.5f;
        const Colour c = eq ? eqCol : eqCol.withAlpha (0.35f);
        g.setColour (c.withAlpha (0.95f * c.getFloatAlpha())); g.fillRect (Rectangle<float> (a, y - 5.0f, b - a, 10.0f));
        g.setColour (Colours::white.withAlpha (eq ? 0.35f : 0.1f)); g.fillRect (Rectangle<float> (a, y - 5.0f, b - a, 3.0f));
        Path tl, th;
        tl.addTriangle (xl, y + 6.0f, xl - 5.0f, y + 14.0f, xl + 5.0f, y + 14.0f);
        th.addTriangle (xh, y - 6.0f, xh - 5.0f, y - 14.0f, xh + 5.0f, y - 14.0f);
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillPath (tl, AffineTransform::translation (1.0f, 1.0f)); g.fillPath (th, AffineTransform::translation (1.0f, 1.0f));
        g.setColour (c); g.fillPath (tl); g.fillPath (th);
    }
}

void PatinaEditor::drawHeader (Graphics& g)
{
    // MAGNITUDE : ligne lumineuse + curseur ivoire
    {
        const float v = norm ("magnitude");
        const float x0 = layout::magX0, x1 = layout::magX1, y = layout::magY;
        const float hx = x0 + (x1 - x0) * v;
        const Colour blue (0xffa9c8ff);
        if (hx > x0 + 3.0f)
        {
            const Rectangle<float> line (x0 + 2.0f, y - 2.0f, hx - x0 - 2.0f, 4.0f);
            for (int i = 3; i >= 1; --i) { g.setColour (blue.withAlpha (0.12f * glow)); g.fillRoundedRectangle (line.expanded (i * 1.4f), 2.0f + i); }
            g.setColour (blue); g.fillRoundedRectangle (line, 2.0f);
            g.setColour (Colours::white.withAlpha (0.9f)); g.fillRoundedRectangle (line.reduced (1.0f, 0.9f), 0.8f);
        }
        const float cw = 16.0f, ch = 30.0f;
        const Rectangle<float> cap (hx - cw * 0.5f, y - ch * 0.5f + 2.0f, cw, ch);
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (cap.translated (1.8f, 1.8f).expanded (0.5f), 5.0f);
        ColourGradient cyl (Colour (0xffcfc8b6), cap.getX(), 0.0f, Colour (0xff8e8676), cap.getRight(), 0.0f, false);
        cyl.addColour (0.22, Colour (0xfff7f3ea)); cyl.addColour (0.45, Colour (0xffe3dccb)); cyl.addColour (0.8, Colour (0xffbdb5a2));
        g.setGradientFill (cyl); g.fillRoundedRectangle (cap, 5.0f);
        ColourGradient vert (Colours::white.withAlpha (0.35f), 0.0f, cap.getY(), Colours::black.withAlpha (0.3f), 0.0f, cap.getBottom(), false);
        g.setGradientFill (vert); g.fillRoundedRectangle (cap, 5.0f);
        g.setColour (Colour (0xff1e1b17)); g.fillRoundedRectangle (Rectangle<float> (hx - 1.0f, cap.getY() + 1.5f, 2.0f, ch - 3.0f), 1.0f);
        g.setColour (Colours::white.withAlpha (0.55f)); g.fillRect (Rectangle<float> (hx + 1.0f, cap.getY() + 1.5f, 0.8f, ch - 3.0f));
    }
    // pastille presets / ligne d'etat
    {
        const auto r = layout::pill;
        g.setFont (Font (FontOptions (mediumFace).withHeight (12.6f)));
        const auto textArea = Rectangle<float> (r.getX() + 52.0f, r.getY(), r.getWidth() - 104.0f, r.getHeight());
        if (statusAlpha > 0.0f)
        {
            g.setColour (Colour (0xff131113).withAlpha (statusAlpha));
            g.fillRoundedRectangle (r.reduced (2.0f), (r.getHeight() - 4.0f) * 0.5f);
            g.setColour (statusInk.withAlpha (statusAlpha));
            g.drawFittedText (statusText, textArea.expanded (30.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.6f);
        }
        const float a = 1.0f - statusAlpha;
        if (a > 0.0f)
        {
            g.setColour (pillInk.withAlpha ((hover.t == T::pillName ? 1.0f : 0.92f) * a));
            g.drawFittedText (presetText, textArea.toNearestInt(), Justification::centred, 1, 0.7f);
        }
        auto tri = [&] (float cx, bool left, bool hot)
        {
            Path p; const float cy = r.getCentreY();
            if (left) p.addTriangle (cx - 2.5f, cy, cx + 2.5f, cy - 4.0f, cx + 2.5f, cy + 4.0f);
            else      p.addTriangle (cx + 2.5f, cy, cx - 2.5f, cy - 4.0f, cx - 2.5f, cy + 4.0f);
            if (hot) { g.setColour (pillInk); g.fillPath (p); }
        };
        tri (368.5f, true, hover.t == T::pillPrev);
        tri (377.5f, false, hover.t == T::pillNext);
    }
}

void PatinaEditor::drawDisplays (Graphics& g)
{
    auto& vis = proc.vis();
    const int w = vis.write.load();
    const float t = (float) animPhase;
    for (int i = 0; i < 6; ++i)
    {
        const auto& d = layout::displays[i];
        const Colour acc (d.acc);
        const float amt = norm (bigIds[i]) * norm ("magnitude") * (plain (onIds[i]) > 0.5f ? 1.0f : 0.25f);
        const float act = 0.35f + 0.65f * jlimit (0.0f, 1.0f, amt * 2.0f);
        const Colour col = acc.withMultipliedAlpha (act);
        Path p;
        switch (i)
        {
            case 0:     // forme d'onde du bruit
            {
                for (int k = 0; k < 120; ++k)
                {
                    const float nv = vis.noise[(w - 120 + k) & 255];
                    const float v = nv > 1.0e-6f ? jlimit (0.0f, 1.0f, (20.0f * std::log10 (nv) + 54.0f) / 48.0f) : 0.0f;
                    const float x = d.x - 66.0f + (float) k * 132.0f / 120.0f;
                    const float h = 1.0f + v * 28.0f;
                    p.addRectangle (x, d.y - h, 0.9f, h * 1.9f);
                }
                g.setColour (col.withMultipliedAlpha (0.25f * glow)); g.fillPath (p, AffineTransform::translation (0.0f, 0.0f).scaled (1.0f, 1.0f));
                g.setColour (col); g.fillPath (p);
                continue;
            }
            case 1:     // courbe du pleurage
            {
                for (int k = 0; k <= 132; ++k)
                {
                    const float v = jlimit (-1.2f, 1.2f, vis.wobble[(w - 133 + k) & 255]);
                    const float x = d.x - 66.0f + (float) k;
                    const float y = d.y - v * 20.0f;
                    if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                glowStroke (g, p, col, 2.0f, 0.8f * glow);
                continue;
            }
            case 2:     // deux lampes qui rougeoient avec la distorsion
            {
                const float drive = vis.drive.load();
                auto tube = [&] (float x, float y, float s)
                {
                    const float tw = 14.0f * s, th = 44.0f * s;
                    Path b;
                    b.startNewSubPath (x - tw, y + th * 0.5f); b.lineTo (x - tw, y - th * 0.5f + tw);
                    b.addCentredArc (x, y - th * 0.5f + tw, tw, tw, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi);
                    b.lineTo (x + tw, y + th * 0.5f); b.closeSubPath();
                    const auto core = Rectangle<float> (x - tw * 0.45f, y - th * 0.12f, tw * 0.9f, th * 0.42f);
                    const float heat = 0.18f + 0.7f * drive * (0.85f + 0.15f * std::sin (t * 7.0f + x));
                    for (int r = 3; r >= 1; --r) { g.setColour (acc.withAlpha (heat * 0.18f * glow)); g.fillRoundedRectangle (core.expanded (r * 2.0f), tw * 0.5f); }
                    g.setColour (acc.withAlpha (heat)); g.fillRoundedRectangle (core, tw * 0.4f);
                    glowStroke (g, b, col, 2.0f, 0.6f * glow);
                    Path pins;
                    for (float px : { -0.9f, -0.3f, 0.3f, 0.9f }) { pins.startNewSubPath (x + px * tw, y + th * 0.5f); pins.lineTo (x + px * tw, y + th * 0.5f + 6.5f); }
                    g.setColour (col); g.strokePath (pins, PathStrokeType (1.6f));
                };
                tube (d.x - 10.0f, d.y - 6.0f, 0.78f);
                tube (d.x + 12.0f, d.y + 2.0f, 0.78f);
                continue;
            }
            case 3:     // sinus echantillonne et quantifie (suit RATE / BITS)
            {
                const float rate = jlimit (0.004f, 1.0f, vis.rate.load()), bits = vis.bits.load();
                const int steps = jlimit (8, 132, (int) (132.0f * std::pow (rate, 0.45f)));
                const float q = std::pow (2.0f, jlimit (1.0f, 6.0f, (bits - 2.0f) * 0.42f + 1.0f));
                float prevY = 0.0f;
                for (int k = 0; k <= steps; ++k)
                {
                    const float u = (float) k / (float) steps;
                    const float ph = MathConstants<float>::twoPi * (1.0f * u + 2.6f * u * u) + t * 1.6f;
                    float yv = -std::sin (ph);
                    yv = std::round (yv * q) / q;
                    const float x = d.x - 66.0f + u * 132.0f, y = d.y + 20.0f * yv;
                    if (k == 0) p.startNewSubPath (x, y);
                    else { p.lineTo (x, prevY); p.lineTo (x, y); }
                    prevY = y;
                }
                glowStroke (g, p, col, 1.8f, 0.8f * glow);
                continue;
            }
            case 4:     // deux cercles a facettes qui respirent avec la reverberation
            {
                const float lvl = vis.space.load();
                auto poly = [&] (float x, float y, float r, int n, float rot)
                {
                    for (int kk = 0; kk <= n; ++kk)
                    {
                        const float a = MathConstants<float>::twoPi * (float) kk / (float) n + rot;
                        const Point<float> q (x + r * std::cos (a), y + r * std::sin (a));
                        if (kk == 0) p.startNewSubPath (q); else p.lineTo (q);
                    }
                };
                const float br = 1.0f + 0.12f * lvl + 0.03f * std::sin (t * 1.3f);
                poly (d.x - 14.0f, d.y, 19.0f * br, 15, t * 0.05f);
                poly (d.x + 17.0f, d.y + 1.0f, 16.0f * br, 13, -t * 0.07f);
                glowStroke (g, p, col, 2.0f, 0.7f * glow);
                continue;
            }
            default:    // deux pistes (gauche / droite) avec leurs pertes
            {
                for (int ch = 0; ch < 2; ++ch)
                {
                    Path q;
                    const float* src = ch == 0 ? vis.magL : vis.magR;
                    for (int kk = 0; kk <= 90; ++kk)
                    {
                        const float gn = src[(w - 91 + kk) & 255];
                        const float db = jlimit (-30.0f, 6.0f, 20.0f * std::log10 (jmax (1.0e-3f, gn)));
                        const float x = d.x - 66.0f + (float) kk * 132.0f / 90.0f;
                        const float y = d.y - 10.0f - db * 1.8f + (ch == 0 ? -1.5f : 1.5f);
                        if (kk == 0) q.startNewSubPath (x, y); else q.lineTo (x, y);
                    }
                    glowStroke (g, q, (ch == 0 ? Colour (0xffc9d4f7) : Colour (0xfff2a03a)).withMultipliedAlpha (act), 1.6f, 0.6f * glow);
                }
                continue;
            }
        }
    }
}

//==============================================================================
// Souris
//==============================================================================
PatinaEditor::Hit PatinaEditor::hitAt (Point<float> u) const
{
    using namespace layout;
    // en-tete
    if (pill.contains (u))
    {
        if (u.x < pill.getX() + 26.0f) return { T::pillPrev, 0 };
        if (u.x < pill.getX() + 44.0f) return { T::pillNext, 0 };
        if (u.x > pill.getRight() - 52.0f) return { T::pillSave, 0 };
        return { T::pillName, 0 };
    }
    if (menuBtn.contains (u)) return { T::menu, 0 };
    if (Rectangle<float> (magX0 - 10.0f, magY - 16.0f, magX1 - magX0 + 20.0f, 36.0f).contains (u)) return { T::magnitude, 0 };
    // modules
    for (int i = 0; i < (int) std::size (buttons); ++i)
        if (u.getDistanceFrom ({ buttons[i].x, buttons[i].y }) < buttons[i].r + 3.0f) return { T::button, i };
    for (int i = 0; i < (int) std::size (selectors); ++i)
    {
        const auto& s = selectors[i];
        const Rectangle<float> r (s.x - s.w * 0.5f, s.y, s.w, s.h);
        if (r.contains (u)) return { u.x < r.getX() + 27.0f ? T::selPrev : (u.x > r.getRight() - 27.0f ? T::selNext : T::selName), i };
    }
    for (int i = 0; i < (int) std::size (hsliders); ++i)
    {
        const auto& h = hsliders[i];
        if (Rectangle<float> (h.x0 - 8.0f, h.y0 - 6.0f, h.x1 - h.x0 + 16.0f, h.y1 - h.y0 + 12.0f).contains (u)) return { T::hslider, i };
    }
    for (int i = 0; i < (int) std::size (vsliders); ++i)
    {
        const auto& vs = vsliders[i];
        if (vs.cut && Rectangle<float> (vs.x - 16.0f, vs.cutY - 8.0f, 32.0f, 16.0f).contains (u)) return { T::digCut, i };
        if (Rectangle<float> (vs.x - 14.0f, vs.y0 - 10.0f, 28.0f, vs.y1 - vs.y0 + 20.0f).contains (u))
        {
            String lo, hi; vIds (vs.id, lo, hi);
            const float yLo = vs.y1 - (vs.y1 - vs.y0) * norm (lo), yHi = vs.y1 - (vs.y1 - vs.y0) * norm (hi);
            const float dl = std::abs (u.y - yLo), dh = std::abs (u.y - yHi);
            if (jmin (dl, dh) < 7.0f) return { dl < dh ? T::vLo : T::vHi, i };
            if (u.y > jmin (yLo, yHi) && u.y < jmax (yLo, yHi)) return { T::vBand, i };
            return { dl < dh ? T::vLo : T::vHi, i };
        }
    }
    for (int i = 0; i < (int) std::size (flux); ++i)
    {
        const auto& f = flux[i];
        if (Rectangle<float> (f.x0 - 8.0f, f.y - 8.0f, f.x1 - f.x0 + 16.0f, 16.0f).contains (u)) return { T::flux, i };
    }
    // bas
    for (int i = 0; i < (int) std::size (big); ++i)
        if (u.getDistanceFrom ({ big[i].ledX, big[i].ledY }) < 10.0f) return { T::led, i };
    if (eqLed.expanded (4.0f).contains (u)) return { T::eqLed, 0 };
    for (int i = 0; i < (int) std::size (modes); ++i)
    {
        const auto& md = modes[i];
        if (Rectangle<float> (md.x, md.y, md.w, md.h).contains (u)) return { T::modeTop, i };
        if (Rectangle<float> (md.x, md.y + md.h + 1.0f, md.w, md.h).contains (u)) return { T::modeBot, i };
    }
    if (Rectangle<float> (cutX0 - 8.0f, cutY - 18.0f, cutX1 - cutX0 + 16.0f, 36.0f).contains (u))
    {
        const float xl = cutX0 + (cutX1 - cutX0) * norm ("lowCut"), xh = cutX0 + (cutX1 - cutX0) * norm ("highCut");
        const float dl = std::abs (u.x - xl), dh = std::abs (u.x - xh);
        if (jmin (dl, dh) < 7.0f) return { dl <= dh ? T::cutLo : T::cutHi, 0 };
        if (u.x > jmin (xl, xh) && u.x < jmax (xl, xh)) return { T::cutBand, 0 };
        return { dl <= dh ? T::cutLo : T::cutHi, 0 };
    }
    return {};
}

String PatinaEditor::paramIdFor (const Hit& h) const
{
    using namespace layout;
    String lo, hi;
    switch (h.t)
    {
        case T::button:   return buttons[h.i].id;
        case T::selPrev: case T::selNext: case T::selName: return selectors[h.i].id;
        case T::hslider:  return hsliders[h.i].id;
        case T::vLo:      vIds (vsliders[h.i].id, lo, hi); return lo;
        case T::vHi: case T::vBand: vIds (vsliders[h.i].id, lo, hi); return hi;
        case T::digCut:   return "digCut";
        case T::flux:     return flux[h.i].id;
        case T::modeTop: case T::modeBot: return modes[h.i].id;
        case T::eqLed:    return "eqOn";
        case T::cutLo:    return "lowCut";
        case T::cutHi: case T::cutBand: return "highCut";
        case T::magnitude: return "magnitude";
        case T::led:      return onIds[h.i];
        default:          return {};
    }
}

int PatinaEditor::paramIndexFor (const Hit& h) const
{
    const auto id = paramIdFor (h);
    return id.isNotEmpty() ? PatinaProcessor::specIndex (id) : -1;
}

void PatinaEditor::mouseMove (const MouseEvent& e)
{
    const auto h = hitAt (toUnits (e.position));
    if (! (h == hover)) { askRepaint (hoverArea (hover)); hover = h; askRepaint (hoverArea (hover)); }
    setMouseCursor (h.t != T::none ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void PatinaEditor::mouseExit (const MouseEvent&) { if (hover.t != T::none) { askRepaint (hoverArea (hover)); hover = {}; } }

// seuls les selecteurs et la pastille ont un etat de survol visible
Rectangle<float> PatinaEditor::hoverArea (const Hit& h) const
{
    switch (h.t)
    {
        case T::selPrev: case T::selNext: case T::selName:
        {
            const auto& se = layout::selectors[h.i];
            return Rectangle<float> (se.x - se.w * 0.5f, se.y, se.w, se.h).expanded (4.0f);
        }
        case T::pillPrev: case T::pillNext: case T::pillName: case T::pillSave: return layout::pill.expanded (3.0f);
        default: return {};
    }
}

void PatinaEditor::mouseDown (const MouseEvent& e)
{
    const auto u = toUnits (e.position);
    const auto h = hitAt (u);
    if (e.mods.isPopupMenu())
    {
        if (h.t == T::pillPrev || h.t == T::pillNext || h.t == T::pillName || h.t == T::pillSave || h.t == T::menu || h.t == T::none)
            showContextMenu (-1);
        else
            showContextMenu (paramIndexFor (h));
        return;
    }
    if (statusAlpha > 0.0f && layout::pill.contains (u)) statusUntil = 0.0;
    const auto id = paramIdFor (h);
    switch (h.t)
    {
        case T::button: case T::digCut: case T::eqLed: case T::led: toggle (id); return;
        case T::selPrev: stepChoice (id, -1, id == "noiseType" ? patina::numNoiseTypes : patina::numDistTypes); return;
        case T::selNext: stepChoice (id, 1, id == "noiseType" ? patina::numNoiseTypes : patina::numDistTypes); return;
        case T::selName:
        {
            const auto& s = layout::selectors[h.i];
            showChoiceMenu (id, id == "noiseType" ? patina::numNoiseTypes : patina::numDistTypes, { s.x, s.y + s.h });
            return;
        }
        case T::modeTop: setPlain (id, 0.0f); return;
        case T::modeBot: setPlain (id, 1.0f); return;
        case T::pillPrev: stepPreset (-1); return;
        case T::pillNext: stepPreset (1); return;
        case T::pillName: showPresetMenu (u); return;
        case T::pillSave:
        {
            // preset utilisateur en cours : l'enregistrer tel quel ou sous un autre nom ; sinon demander un nom
            if (proc.isUserPreset (proc.presetName))
            {
                PopupMenu save; save.setLookAndFeel (&menuLnf);
                NineHandsMenu::addHeader (save, menuLnf.f, NineHandsMenu::icoSave, menuAccent, "Save Preset", presetLine());
                NineHandsMenu::addItem (save, 3000, "Save \"" + proc.presetName + "\"", NineHandsMenu::icoSave);
                NineHandsMenu::addItem (save, 3001, "Save As New Preset...", NineHandsMenu::icoSave);
                save.showMenuAsync (PopupMenu::Options().withMousePosition(),
                    [safe = Component::SafePointer<PatinaEditor> (this)] (int r) { if (safe != nullptr) safe->handlePresetResult (r); });
            }
            else askUserPresetName (proc.presetName);
            return;
        }
        case T::menu: showContextMenu (-1); return;
        case T::none: return;
        default: break;
    }
    // curseurs : glisser
    drag = h;
    if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
    if (h.t == T::vBand)
    {
        String lo, hi; vIds (layout::vsliders[h.i].id, lo, hi);
        if (auto* p = proc.apvts.getParameter (lo)) p->beginChangeGesture();
        dragBandLo = norm (lo); dragBandHi = norm (hi); dragGrab = u.y;
    }
    else if (h.t == T::cutBand)
    {
        if (auto* p = proc.apvts.getParameter ("lowCut")) p->beginChangeGesture();
        dragBandLo = norm ("lowCut"); dragBandHi = norm ("highCut"); dragGrab = u.x;
    }
    mouseDrag (e);
}

void PatinaEditor::mouseDrag (const MouseEvent& e)
{
    if (drag.t == T::none) return;
    const auto u = toUnits (e.position);
    const auto id = paramIdFor (drag);
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
    auto horiz = [&] (float x0, float x1) { return (u.x - x0) / (x1 - x0); };
    switch (drag.t)
    {
        case T::hslider: { const auto& h = layout::hsliders[drag.i]; setNorm (id, horiz (h.x0, h.x1), true); break; }
        case T::flux:    { const auto& f = layout::flux[drag.i]; setNorm (id, horiz (f.x0, f.x1), true); break; }
        case T::magnitude: setNorm (id, horiz (layout::magX0, layout::magX1), true); break;
        case T::vLo: case T::vHi:
        {
            const auto& vs = layout::vsliders[drag.i];
            setNorm (id, (vs.y1 - u.y) / (vs.y1 - vs.y0), true);
            break;
        }
        case T::vBand:
        {
            const auto& vs = layout::vsliders[drag.i];
            String lo, hi; vIds (vs.id, lo, hi);
            float d = (dragGrab - u.y) / (vs.y1 - vs.y0) * fine;
            d = jlimit (-dragBandLo, 1.0f - dragBandHi, d);
            setNorm (lo, dragBandLo + d, true); setNorm (hi, dragBandHi + d, true);
            break;
        }
        case T::cutLo: case T::cutHi: setNorm (id, horiz (layout::cutX0, layout::cutX1), true); break;
        case T::cutBand:
        {
            float d = (u.x - dragGrab) / (layout::cutX1 - layout::cutX0) * fine;
            d = jlimit (-dragBandLo, 1.0f - dragBandHi, d);
            setNorm ("lowCut", dragBandLo + d, true); setNorm ("highCut", dragBandHi + d, true);
            break;
        }
        default: break;
    }
}

void PatinaEditor::mouseUp (const MouseEvent&)
{
    if (drag.t == T::none) return;
    if (auto* p = proc.apvts.getParameter (paramIdFor (drag))) p->endChangeGesture();
    if (drag.t == T::vBand)
    {
        String lo, hi; vIds (layout::vsliders[drag.i].id, lo, hi);
        if (auto* p = proc.apvts.getParameter (lo)) p->endChangeGesture();
    }
    if (drag.t == T::cutBand) if (auto* p = proc.apvts.getParameter ("lowCut")) p->endChangeGesture();
    drag = {};
}

void PatinaEditor::mouseDoubleClick (const MouseEvent& e)
{
    const auto h = hitAt (toUnits (e.position));
    switch (h.t)
    {
        case T::hslider: case T::flux: case T::magnitude: case T::vLo: case T::vHi: case T::cutLo: case T::cutHi:
            if (auto* p = proc.apvts.getParameter (paramIdFor (h))) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
            break;
        default: break;
    }
}

void PatinaEditor::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const auto h = hitAt (toUnits (e.position));
    const float d = (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f) * 0.12f;
    switch (h.t)
    {
        case T::hslider: case T::flux: case T::magnitude: case T::vLo: case T::vHi: case T::cutLo: case T::cutHi:
        {
            const auto id = paramIdFor (h);
            setNorm (id, norm (id) + d, false);
            break;
        }
        case T::selPrev: case T::selNext: case T::selName:
        {
            const auto id = paramIdFor (h);
            stepChoice (id, d > 0 ? 1 : -1, id == "noiseType" ? patina::numNoiseTypes : patina::numDistTypes);
            break;
        }
        default: break;
    }
}

//==============================================================================
// Presets
//==============================================================================
// liste complete parcourue par les fleches : presets d'usine puis presets utilisateur (tries par nom)
std::vector<PatinaEditor::PresetRef> PatinaEditor::allPresets()
{
    std::vector<PresetRef> v;
    const auto& fp = PatinaProcessor::factoryPresets();
    for (int i = 0; i < (int) fp.size(); ++i) v.push_back ({ false, i, String::fromUTF8 (fp[(size_t) i].name) });
    const auto& up = proc.userPresets (true);
    for (int i = 0; i < (int) up.size(); ++i) v.push_back ({ true, i, up[(size_t) i].name });
    return v;
}

void PatinaEditor::stepPreset (int delta)
{
    const auto list = allPresets();
    const int n = (int) list.size();
    int cur = -1;
    for (int i = 0; i < n; ++i)
        if (list[(size_t) i].name == proc.presetName && (list[(size_t) i].user == proc.isUserPreset (proc.presetName))) { cur = i; break; }
    const int next = cur < 0 ? (delta > 0 ? 0 : n - 1) : (cur + delta + n) % n;
    const auto& p = list[(size_t) next];
    if (p.user) proc.loadUserPreset (p.name);
    else
    {
        proc.setCurrentProgram (p.index);
        proc.updateHostDisplay (AudioProcessor::ChangeDetails().withProgramChanged (true));
    }
}

void PatinaEditor::askUserPresetName (const String& suggestion)
{
    nameDialog = std::make_unique<AlertWindow> ("Save Preset", "Preset name:", MessageBoxIconType::NoIcon, this);
    nameDialog->addTextEditor ("name", suggestion.isNotEmpty() && suggestion != "Untitled" ? suggestion : String ("My Preset"));
    if (auto* te = nameDialog->getTextEditor ("name")) te->setLookAndFeel (&menuLnf);   // clic droit : menu standard du plugin
    nameDialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    nameDialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    nameDialog->enterModalState (true, ModalCallbackFunction::create ([this] (int r)
    {
        if (r == 1 && nameDialog != nullptr)
        {
            auto n = nameDialog->getTextEditorContents ("name").trim().removeCharacters ("\"<>");
            if (n.isEmpty()) n = "My Preset";
            for (const auto& fp : PatinaProcessor::factoryPresets())            // jamais le nom d'un preset d'usine
                if (n.equalsIgnoreCase (String::fromUTF8 (fp.name))) { n << " (User)"; break; }
            const bool existed = proc.isUserPreset (n);
            proc.saveUserPreset (n);
            flash ((existed ? "Overwritten  " : "Saved  ") + n);
        }
        nameDialog.reset();
    }), false);
}

// saisie d'une valeur au clavier (clic droit sur un reglage > Set Value)
void PatinaEditor::askValue (int si)
{
    const auto& sp = PatinaProcessor::spec (si);
    valueDialog = std::make_unique<AlertWindow> (String (sp.name), "Value:", MessageBoxIconType::NoIcon, this);
    valueDialog->addTextEditor ("v", PatinaProcessor::valueText (si, proc.rawValue (sp.id)));
    if (auto* te = valueDialog->getTextEditor ("v")) te->setLookAndFeel (&menuLnf);
    valueDialog->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
    valueDialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    valueDialog->enterModalState (true, ModalCallbackFunction::create ([this, si] (int r)
    {
        if (r == 1 && valueDialog != nullptr)
        {
            const auto& spc = PatinaProcessor::spec (si);
            const auto t = valueDialog->getTextEditorContents ("v").trim().toLowerCase();
            const auto num = t.retainCharacters ("0123456789.,-+").replaceCharacter (',', '.');
            if (num.containsAnyOf ("0123456789"))
            {
                float v = num.getFloatValue();
                switch (spc.unit)
                {
                    case PatinaProcessor::uHz:      if (t.contains ("k")) v *= 1000.0f; break;
                    case PatinaProcessor::uPct: case PatinaProcessor::uBipolar: case PatinaProcessor::uWidth: v /= 100.0f; break;
                    default: break;
                }
                setPlain (spc.id, jlimit (spc.min, spc.max, v));
            }
        }
        valueDialog.reset();
    }), false);
}

void PatinaEditor::doUndo (bool isRedo)
{
    if (isRedo ? proc.redo() : proc.undo()) flash (isRedo ? "Redo" : "Undo", 1.2);
    else flash (isRedo ? "Nothing to redo" : "Nothing to undo", 1.2);
}

bool PatinaEditor::keyPressed (const KeyPress& k)
{
    const auto m = k.getModifiers();
    if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { doUndo (m.isShiftDown()); return true; }
    if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { doUndo (true); return true; }
    return false;
}

static void addFactory (PopupMenu& m, const PatinaProcessor& proc, int base)
{
    const auto& fp = PatinaProcessor::factoryPresets();
    StringArray cats;
    for (const auto& p : fp) cats.addIfNotAlreadyThere (p.category);
    const bool userCur = proc.isUserPreset (proc.presetName);
    for (const auto& c : cats)
    {
        PopupMenu sub;
        bool any = false;
        for (int i = 0; i < (int) fp.size(); ++i)
            if (c == fp[(size_t) i].category)
            {
                const bool cur = ! userCur && proc.presetName == String::fromUTF8 (fp[(size_t) i].name);
                any = any || cur;
                NineHandsMenu::addItem (sub, base + i, String::fromUTF8 (fp[(size_t) i].name), NineHandsMenu::icoDot, true, cur);
            }
        m.addSubMenu (c, sub, true, nullptr, any);
    }
}

// bloc presets commun a la pastille et au menu clic droit
void PatinaEditor::addPresetItems (PopupMenu& m)
{
    using namespace NineHandsMenu;
    m.addSectionHeader ("Factory Presets");
    addFactory (m, proc, 100);
    m.addSeparator();
    const auto& up = proc.userPresets (true);
    PopupMenu user;
    for (int i = 0; i < (int) up.size(); ++i)
        addItem (user, 2000 + i, up[(size_t) i].name, icoDot, true, up[(size_t) i].name == proc.presetName);
    if (up.empty()) user.addItem (-1, "(no user preset yet)", false);
    NineHandsMenu::addSubMenu (m, "User Presets", user, icoLoad);
    const bool isUser = proc.isUserPreset (proc.presetName);
    if (isUser) addItem (m, 3000, "Save \"" + proc.presetName + "\"", icoSave, proc.presetDirty.load());
    addItem (m, 3001, "Save As New Preset...", icoSave);
    if (isUser) addItem (m, 3002, "Delete \"" + proc.presetName + "\"", icoClear);
    m.addSeparator();
    addItem (m, 3003, "Set As Startup Preset", icoPreset);
    if (proc.hasStartupPreset()) addItem (m, 3004, "Reset Startup Preset", icoClear);
    m.addSeparator();
    addItem (m, 3010, "Undo", icoNone, proc.canUndo());
    addItem (m, 3011, "Redo", icoNone, proc.canRedo());
}

bool PatinaEditor::handlePresetResult (int r)
{
    auto& pr = proc;
    if (r >= 100 && r < 200)
    {
        pr.setCurrentProgram (r - 100);
        pr.updateHostDisplay (AudioProcessor::ChangeDetails().withProgramChanged (true));
    }
    else if (r >= 2000 && r < 3000)
    {
        const auto& up = pr.userPresets();
        if (isPositiveAndBelow (r - 2000, (int) up.size())) pr.loadUserPreset (up[(size_t) (r - 2000)].name);
    }
    else if (r == 3000) { pr.saveUserPreset (pr.presetName); flash ("Saved  " + pr.presetName); }
    else if (r == 3001) askUserPresetName (pr.presetName);
    else if (r == 3002)
    {
        const auto n = pr.presetName;
        auto opts = MessageBoxOptions().withIconType (MessageBoxIconType::NoIcon).withTitle ("Delete Preset")
                      .withMessage ("Delete the user preset \"" + n + "\" ?").withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this);
        AlertWindow::showAsync (opts, [safe = Component::SafePointer<PatinaEditor> (this), n] (int b)
        {
            if (safe == nullptr || b != 1) return;
            safe->proc.deleteUserPreset (n);
            safe->proc.presetDirty = true;
            safe->flash ("Deleted  " + n);
        });
    }
    else if (r == 3003) { pr.setStartupPreset(); flash ("Startup preset set"); }
    else if (r == 3004) { pr.clearStartupPreset(); flash ("Startup preset reset"); }
    else if (r == 3010) doUndo (false);
    else if (r == 3011) doUndo (true);
    else return false;
    return true;
}

void PatinaEditor::showPresetMenu (Point<float>)
{
    PopupMenu m;
    m.setLookAndFeel (&menuLnf);
    NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoPreset, menuAccent, "Presets", presetLine());
    addPresetItems (m);
    const auto area = layout::pill.transformedBy (AffineTransform::scale (k())).getSmallestIntegerContainer();
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area)),
        [safe = Component::SafePointer<PatinaEditor> (this)] (int r)
        {
            if (safe != nullptr && r != 0) safe->handlePresetResult (r);
        });
}

//==============================================================================
// Menu clic droit (design d'Octopus), toujours ouvert a l'endroit du clic
//==============================================================================
PopupMenu PatinaEditor::buildContextMenu (int learnIdx)
{
    using namespace NineHandsMenu;
    PopupMenu menu;
    menu.setLookAndFeel (&menuLnf);
    auto ccText = [this] (int i) { const int cc = proc.ccMap[i].load(); return cc >= 0 ? "CC " + String (cc) : String ("not assigned"); };
    const int lt = proc.learnTarget.load();
    const int n = PatinaProcessor::numSpecs();
    if (learnIdx >= 0 && learnIdx < n)
    {
        const auto& s = PatinaProcessor::spec (learnIdx);
        addHeader (menu, menuLnf.f, s.kind == PatinaProcessor::kBool ? icoSwitch : icoKnob, menuAccent, s.name, "MIDI: " + ccText (learnIdx));
        if (s.kind == PatinaProcessor::kFloat && s.unit != PatinaProcessor::uBalance)
            addItem (menu, 1300 + learnIdx, "Set Value...", icoKnob);
        addItem (menu, 1400 + learnIdx, "Reset To Default", icoClear);
        menu.addSeparator();
        addItem (menu, 1000 + learnIdx, "MIDI Learn: " + String (s.name), icoMidi, true, lt == learnIdx);
        addItem (menu, 1100 + learnIdx, "Clear MIDI: " + String (s.name), icoClear, proc.ccMap[learnIdx].load() >= 0);
        addItem (menu, 1200, "Cancel MIDI Learn", icoNone, lt >= 0);
        return menu;
    }

    addHeader (menu, menuLnf.f, icoPedal, menuAccent, "Patina", presetLine());
    addPresetItems (menu);
    menu.addSeparator();

    PopupMenu midi;
    midi.addSectionHeader ("MIDI Learn");
    // groupes : gros potards et MAGNITUDE en tete, puis chaque module
    struct Group { const char* name; int from, to; };
    const Group groups[] = { { "Main", 0, 12 }, { "Flux", 13, 18 }, { "Noise", 19, 23 }, { "Wobble", 24, 28 }, { "Distort", 29, 32 },
                             { "Digital", 33, 38 }, { "Space", 39, 43 }, { "Magnetic", 44, 47 }, { "Master", 48, n - 1 } };
    for (const auto& gr : groups)
    {
        PopupMenu sub;
        for (int i = gr.from; i <= jmin (gr.to, n - 1); ++i)
            NineHandsMenu::addItem (sub, 1000 + i, "Learn: " + String (PatinaProcessor::spec (i).name) + " (" + ccText (i) + ")",
                                    PatinaProcessor::spec (i).kind == PatinaProcessor::kBool ? NineHandsMenu::icoSwitch : NineHandsMenu::icoMidi, true, lt == i);
        midi.addSubMenu (gr.name, sub);
    }
    midi.addSeparator();
    midi.addItem (1200, "Cancel MIDI Learn", lt >= 0);
    midi.addItem (1201, "Clear All MIDI Assignments");
    midi.addSeparator();
    NineHandsWindow::addMidiFootswitchMode (midi, proc.rawValue ("ccmomentary") < 0.5f);
    midi.addSeparator();
    NineHandsWindow::addProgramChangeInfo (midi);
    menu.addSubMenu ("MIDI", midi);
    menu.addSeparator();

    const char* names[numSizes] = { "60 %", "75 %", "100 %" };
    const int heights[numSizes] = { sizeHeight (0), sizeHeight (1), sizeHeight (2) };
    menu.addSubMenu ("Plugin Size", NineHandsWindow::sizeMenu (JucePlugin_Name, numSizes, names, heights, getHeight()));
    menu.addSubMenu ("Glow Intensity", NineHandsWindow::glowMenu (roundToInt (glow * 100.0f)));
    return menu;
}

void PatinaEditor::showContextMenu (int learnIdx)
{
    auto menu = buildContextMenu (learnIdx);
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(),
        [safe = Component::SafePointer<PatinaEditor> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& ed = *safe;
            auto& pr = ed.proc;
            int inst = pr.uiSizeIdx.load();
            const int sz = NineHandsWindow::handleSize (r, JucePlugin_Name, numSizes, inst);
            if (sz >= 0) { pr.uiSizeIdx = inst; ed.setWindowHeight (sizeHeight (sz)); return; }
            if (const int pc = NineHandsWindow::handleGlow (r, JucePlugin_Name)) { ed.setGlowPercent (pc); ed.flash ("Glow  " + String (pc) + " %"); return; }
            const int n = PatinaProcessor::numSpecs();
            if (ed.handlePresetResult (r)) return;
            if (r >= 1300 && r < 1300 + n) ed.askValue (r - 1300);
            else if (r >= 1400 && r < 1400 + n)
            {
                if (auto* p = pr.apvts.getParameter (PatinaProcessor::spec (r - 1400).id))
                { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
            }
            else if (r == NineHandsWindow::idLatch || r == NineHandsWindow::idMomentary) pr.setParam ("ccmomentary", r == NineHandsWindow::idMomentary ? 1.0f : 0.0f);
            else if (r >= 1000 && r < 1000 + n)
            {
                const int t = r - 1000;
                pr.learnTarget.store (pr.learnTarget.load() == t ? -1 : t);
            }
            else if (r >= 1100 && r < 1100 + n)
            {
                pr.ccMap[r - 1100].store (-1);
                ed.flash (String (PatinaProcessor::spec (r - 1100).name) + "  MIDI cleared");
            }
            else if (r == 1200) pr.learnTarget.store (-1);
            else if (r == 1201) { pr.learnTarget.store (-1); pr.resetMidiMap(); ed.flash ("All MIDI cleared"); }
        });
}
