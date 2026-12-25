#include "PluginProcessor.h"
#include "NineHandsFolder.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
// Reglages (id, nom, type, min, max, defaut, echelle log, unite). Ordre = ordre du MIDI Learn.
static const PatinaProcessor::Spec kSpecs[] = {
    { "magnitude",     "Magnitude",          PatinaProcessor::kFloat,  0.0f, 1.0f, 1.0f, false, PatinaProcessor::uPct },
    { "noise",         "Noise",              PatinaProcessor::kFloat,  0.0f, 1.0f, 0.22f, false, PatinaProcessor::uPct },
    { "wobble",        "Wobble",             PatinaProcessor::kFloat,  0.0f, 1.0f, 0.18f, false, PatinaProcessor::uPct },
    { "distort",       "Distort",            PatinaProcessor::kFloat,  0.0f, 1.0f, 0.25f, false, PatinaProcessor::uPct },
    { "digital",       "Digital",            PatinaProcessor::kFloat,  0.0f, 1.0f, 0.0f,  false, PatinaProcessor::uPct },
    { "space",         "Space",              PatinaProcessor::kFloat,  0.0f, 1.0f, 0.15f, false, PatinaProcessor::uPct },
    { "magnetic",      "Magnetic",           PatinaProcessor::kFloat,  0.0f, 1.0f, 0.12f, false, PatinaProcessor::uPct },
    { "noiseOn",       "Noise On",           PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "wobbleOn",      "Wobble On",          PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "distortOn",     "Distort On",         PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "digitalOn",     "Digital On",         PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "spaceOn",       "Space On",           PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "magneticOn",    "Magnetic On",        PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "noiseFlux",     "Noise Flux",         PatinaProcessor::kFloat,  0.0f, 1.0f, 0.3f,  false, PatinaProcessor::uPct },
    { "wobFlux",       "Wobble Flux",        PatinaProcessor::kFloat,  0.0f, 1.0f, 0.35f, false, PatinaProcessor::uPct },
    { "distFlux",      "Distort Flux",       PatinaProcessor::kFloat,  0.0f, 1.0f, 0.2f,  false, PatinaProcessor::uPct },
    { "digFlux",       "Digital Flux",       PatinaProcessor::kFloat,  0.0f, 1.0f, 0.2f,  false, PatinaProcessor::uPct },
    { "spaceFlux",     "Space Flux",         PatinaProcessor::kFloat,  0.0f, 1.0f, 0.25f, false, PatinaProcessor::uPct },
    { "magFlux",       "Magnetic Flux",      PatinaProcessor::kFloat,  0.0f, 1.0f, 0.3f,  false, PatinaProcessor::uPct },
    { "noiseType",     "Noise Type",         PatinaProcessor::kChoice, 0, (float) (patina::numNoiseTypes - 1), 1, false, PatinaProcessor::uChoice },
    { "noiseTone",     "Noise Tone",         PatinaProcessor::kFloat, -1.0f, 1.0f, 0.0f, false, PatinaProcessor::uBipolar },
    { "noisePost",     "Noise Routing Post", PatinaProcessor::kBool,   0, 1, 0, false, PatinaProcessor::uOnOff },
    { "noiseFollow",   "Noise Follow",       PatinaProcessor::kFloat,  0.0f, 1.0f, 0.0f, false, PatinaProcessor::uPct },
    { "noiseDuck",     "Noise Duck",         PatinaProcessor::kFloat,  0.0f, 1.0f, 0.0f, false, PatinaProcessor::uPct },
    { "wobBalance",    "Wow / Flutter",      PatinaProcessor::kFloat,  0.0f, 1.0f, 0.3f, false, PatinaProcessor::uBalance },
    { "wowRate",       "Wow Rate",           PatinaProcessor::kFloat,  0.1f, 8.0f, 1.0f, true,  PatinaProcessor::uHz },
    { "flutterRate",   "Flutter Rate",       PatinaProcessor::kFloat,  2.0f, 30.0f, 10.0f, true, PatinaProcessor::uHz },
    { "wobStereo",     "Wobble Stereo",      PatinaProcessor::kBool,   0, 1, 0, false, PatinaProcessor::uOnOff },
    { "wobMix",        "Wobble Mix",         PatinaProcessor::kFloat,  0.0f, 1.0f, 1.0f, false, PatinaProcessor::uPct },
    { "distType",      "Distort Type",       PatinaProcessor::kChoice, 0, (float) (patina::numDistTypes - 1), 1, false, PatinaProcessor::uChoice },
    { "distLo",        "Distort Focus Low",  PatinaProcessor::kFloat,  20.0f, 20000.0f, 20.0f, true, PatinaProcessor::uHz },
    { "distHi",        "Distort Focus High", PatinaProcessor::kFloat,  20.0f, 20000.0f, 20000.0f, true, PatinaProcessor::uHz },
    { "distMix",       "Distort Mix",        PatinaProcessor::kFloat,  0.0f, 1.0f, 1.0f, false, PatinaProcessor::uPct },
    { "digBalance",    "Rate / Bits",        PatinaProcessor::kFloat,  0.0f, 1.0f, 0.5f, false, PatinaProcessor::uBalance },
    { "digLo",         "Digital Focus Low",  PatinaProcessor::kFloat,  20.0f, 20000.0f, 20.0f, true, PatinaProcessor::uHz },
    { "digHi",         "Digital Focus High", PatinaProcessor::kFloat,  20.0f, 20000.0f, 20000.0f, true, PatinaProcessor::uHz },
    { "digCut",        "Digital Cut",        PatinaProcessor::kBool,   0, 1, 0, false, PatinaProcessor::uOnOff },
    { "digSmooth",     "Digital Smooth",     PatinaProcessor::kFloat,  0.0f, 1.0f, 0.3f, false, PatinaProcessor::uPct },
    { "digMix",        "Digital Mix",        PatinaProcessor::kFloat,  0.0f, 1.0f, 1.0f, false, PatinaProcessor::uPct },
    { "spaceDecay",    "Space Decay",        PatinaProcessor::kFloat,  0.0f, 1.0f, 0.45f, false, PatinaProcessor::uPct },
    { "spaceLo",       "Space Focus Low",    PatinaProcessor::kFloat,  20.0f, 20000.0f, 120.0f, true, PatinaProcessor::uHz },
    { "spaceHi",       "Space Focus High",   PatinaProcessor::kFloat,  20.0f, 20000.0f, 9000.0f, true, PatinaProcessor::uHz },
    { "spacePredelay", "Space Predelay",     PatinaProcessor::kFloat,  0.0f, 250.0f, 20.0f, false, PatinaProcessor::uMs },
    { "spaceStereo",   "Space Stereo",       PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "magBalance",    "Wear / Flutter",     PatinaProcessor::kFloat,  0.0f, 1.0f, 0.35f, false, PatinaProcessor::uBalance },
    { "magStereo",     "Magnetic Stereo",    PatinaProcessor::kBool,   0, 1, 0, false, PatinaProcessor::uOnOff },
    { "magRate",       "Magnetic Rate",      PatinaProcessor::kFloat,  0.0f, 1.0f, 0.4f, false, PatinaProcessor::uPct },
    { "magDropouts",   "Dropouts",           PatinaProcessor::kFloat,  0.0f, 1.0f, 0.2f, false, PatinaProcessor::uPct },
    { "inputGain",     "Input Gain",         PatinaProcessor::kFloat, -18.0f, 18.0f, 0.0f, false, PatinaProcessor::uDb },
    { "eqOn",          "EQ On",              PatinaProcessor::kBool,   0, 1, 1, false, PatinaProcessor::uOnOff },
    { "lowCut",        "Low Cut",            PatinaProcessor::kFloat,  20.0f, 20000.0f, 20.0f, true, PatinaProcessor::uHz },
    { "highCut",       "High Cut",           PatinaProcessor::kFloat,  20.0f, 20000.0f, 20000.0f, true, PatinaProcessor::uHz },
    { "lowHard",       "Low Cut Hard",       PatinaProcessor::kBool,   0, 1, 0, false, PatinaProcessor::uOnOff },
    { "highHard",      "High Cut Hard",      PatinaProcessor::kBool,   0, 1, 0, false, PatinaProcessor::uOnOff },
    { "tone",          "Tone",               PatinaProcessor::kFloat, -1.0f, 1.0f, 0.0f, false, PatinaProcessor::uBipolar },
    { "toneMid",       "Tone Mid Mode",      PatinaProcessor::kBool,   0, 1, 0, false, PatinaProcessor::uOnOff },
    { "width",         "Width",              PatinaProcessor::kFloat,  0.0f, 2.0f, 1.0f, false, PatinaProcessor::uWidth },
    { "outputGain",    "Output Gain",        PatinaProcessor::kFloat, -18.0f, 18.0f, 0.0f, false, PatinaProcessor::uDb },
};

enum : int { i_magnitude, i_noise, i_wobble, i_distort, i_digital, i_space, i_magnetic, i_noiseOn, i_wobbleOn, i_distortOn, i_digitalOn, i_spaceOn, i_magneticOn, i_noiseFlux, i_wobFlux, i_distFlux, i_digFlux, i_spaceFlux, i_magFlux, i_noiseType, i_noiseTone, i_noisePost, i_noiseFollow, i_noiseDuck, i_wobBalance, i_wowRate, i_flutterRate, i_wobStereo, i_wobMix, i_distType, i_distLo, i_distHi, i_distMix, i_digBalance, i_digLo, i_digHi, i_digCut, i_digSmooth, i_digMix, i_spaceDecay, i_spaceLo, i_spaceHi, i_spacePredelay, i_spaceStereo, i_magBalance, i_magStereo, i_magRate, i_magDropouts, i_inputGain, i_eqOn, i_lowCut, i_highCut, i_lowHard, i_highHard, i_tone, i_toneMid, i_width, i_outputGain, i_count };
static_assert (i_count == sizeof (kSpecs) / sizeof (kSpecs[0]), "liste des reglages");

int PatinaProcessor::numSpecs() { return (int) (sizeof (kSpecs) / sizeof (kSpecs[0])); }
const PatinaProcessor::Spec& PatinaProcessor::spec (int i) { return kSpecs[jlimit (0, numSpecs() - 1, i)]; }
int PatinaProcessor::specIndex (const String& id)
{
    for (int i = 0; i < numSpecs(); ++i) if (id == kSpecs[i].id) return i;
    return -1;
}

String PatinaProcessor::valueText (int i, float v)
{
    const auto& s = spec (i);
    switch (s.unit)
    {
        case uDb:      return (v >= 0 ? "+" : "") + String (v, 1) + " dB";
        case uHz:      return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : (v < 10.0f ? String (v, 1) : String (roundToInt (v))) + " Hz";
        case uMs:      return String (roundToInt (v)) + " ms";
        case uBipolar: { const int p = roundToInt (v * 100.0f); return p == 0 ? String ("0") : (p > 0 ? "+" : "") + String (p); }
        case uWidth:   return String (roundToInt (v * 100.0f)) + " %";
        case uOnOff:   return String (s.id) == "noisePost" ? (v > 0.5f ? "Post" : "Pre") : (String (s.id).endsWith ("Hard") ? (v > 0.5f ? "Hard" : "Soft")
                              : String (s.id) == "toneMid" ? (v > 0.5f ? "Mid" : "Tilt") : (v > 0.5f ? "On" : "Off"));
        case uChoice:  return String (s.id) == "noiseType" ? String (patina::noiseTypeName (roundToInt (v))) : String (patina::distTypeName (roundToInt (v)));
        case uBalance: { const int p = roundToInt (v * 100.0f); return String (100 - p) + " / " + String (p); }
        default:       return String (roundToInt (v * 100.0f)) + " %";
    }
}

AudioProcessorValueTreeState::ParameterLayout PatinaProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    for (int i = 0; i < numSpecs(); ++i)
    {
        const auto& s = kSpecs[i];
        auto txt = [i] (float v, int) { return valueText (i, v); };
        if (s.kind == kBool)
            p.push_back (std::make_unique<AudioParameterBool> (ParameterID { s.id, 1 }, s.name, s.def > 0.5f,
                                                               AudioParameterBoolAttributes().withStringFromValueFunction ([i] (bool b, int) { return valueText (i, b ? 1.0f : 0.0f); })));
        else if (s.kind == kChoice)
        {
            StringArray names;
            for (int k = 0; k <= (int) s.max; ++k) names.add (valueText (i, (float) k));
            p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { s.id, 1 }, s.name, names, (int) s.def));
        }
        else
        {
            NormalisableRange<float> r (s.min, s.max);
            if (s.logScale)
            {
                const float lo = s.min, hi = s.max;
                r = NormalisableRange<float> (lo, hi,
                    [] (float a, float b, float t) { return a * std::pow (b / a, t); },
                    [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
            }
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { s.id, 1 }, s.name, r, s.def,
                                                                AudioParameterFloatAttributes().withStringFromValueFunction (txt)));
        }
    }
    p.push_back (std::make_unique<AudioParameterInt>  (ParameterID { "midichan", 1 }, "MIDI Channel (0 = Omni)", 0, 16, 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "ccmomentary", 1 }, "Switch CC Momentary", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return { p.begin(), p.end() };
}

//==============================================================================
// Presets usine : "id=valeur" ; ce qui n'est pas cite reprend la valeur par defaut.
const std::vector<FactoryPreset>& PatinaProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> p {
        { "Patina Classic",      "Startup",  "" },
        { "Dusty Vinyl",         "Full Mix", "noise=0.45 noiseType=1 noiseFollow=0.2 wobble=0.25 wobBalance=0.15 wowRate=0.55 distort=0.2 distType=0 space=0 magnetic=0.15 lowCut=40 highCut=11000" },
        { "Worn Cassette",       "Full Mix", "noise=0.35 noiseType=4 wobble=0.35 wobBalance=0.45 wowRate=0.9 flutterRate=12 distort=0.3 distType=2 space=0 magnetic=0.3 magDropouts=0.35 highCut=9000 lowCut=55" },
        { "VHS Memories",        "Keys",     "noise=0.4 noiseType=5 wobble=0.45 wobBalance=0.3 wowRate=0.7 wobStereo=1 wobMix=0.8 distort=0.15 digital=0.15 digBalance=0.7 space=0.3 spaceDecay=0.55 magnetic=0.25 highCut=7500" },
        { "Lo-Fi Beats Drums",   "Drums",    "noise=0.3 noiseType=1 noiseDuck=0.6 wobble=0.1 distort=0.45 distType=1 digital=0.35 digBalance=0.4 digSmooth=0.5 space=0.12 magnetic=0.1 highCut=8000 lowCut=45 tone=-0.2" },
        { "Crunchy Drums",       "Drums",    "noise=0 wobble=0 distort=0.7 distType=4 distLo=180 digital=0.45 digBalance=0.75 digMix=0.7 space=0.1 magnetic=0 tone=0.15 inputGain=3" },
        { "Warm Keys",           "Keys",     "noise=0.15 noiseType=3 wobble=0.3 wobBalance=0.2 wowRate=0.6 distort=0.3 distType=0 space=0.25 spaceDecay=0.5 magnetic=0.1 tone=-0.15" },
        { "Seasick Keys",        "Keys",     "noise=0.2 noiseType=2 wobble=0.85 wobBalance=0.1 wowRate=0.4 wobFlux=0.6 distort=0.15 space=0.3 magnetic=0.2" },
        { "Guitar Chorus",       "Guitar",   "noise=0 wobble=0.6 wobBalance=0.2 wowRate=1.4 wobStereo=1 wobMix=0.5 distort=0 space=0.22 spaceDecay=0.5 magnetic=0" },
        { "Spring Guitar",       "Guitar",   "noise=0.1 noiseType=10 wobble=0.1 distort=0.35 distType=1 space=0.45 spaceDecay=0.55 spaceLo=300 spaceHi=4500 spacePredelay=10 magnetic=0" },
        { "Bass Grit",           "Bass",     "noise=0 wobble=0 distort=0.6 distType=2 distLo=120 distMix=0.6 digital=0.2 digBalance=0.8 digLo=200 space=0 magnetic=0 lowCut=25" },
        { "Full Mix Glue",       "Full Mix", "noise=0.12 noiseType=3 wobble=0.08 distort=0.18 distType=2 space=0 magnetic=0.05 tone=-0.05" },
        { "Old Radio",           "Post",     "noise=0.4 noiseType=6 wobble=0.15 distort=0.4 distType=3 digital=0.2 space=0 magnetic=0.2 lowCut=350 highCut=3500 lowHard=1 highHard=1 toneMid=1 tone=0.4 width=0" },
        { "8-Bit Dream",         "Keys",     "noise=0.2 noiseType=11 wobble=0 distort=0 digital=0.75 digBalance=0.5 digSmooth=0.1 space=0.3 spaceDecay=0.6 magnetic=0" },
        { "Broken Speaker",      "Post",     "noise=0.15 noiseType=10 distort=0.8 distType=3 distLo=250 distHi=6000 space=0 magnetic=0.3 magDropouts=0.4 lowCut=150 highCut=6000" },
        { "Tape Dropouts",       "Post",     "noise=0.25 noiseType=2 wobble=0.35 distort=0.2 magnetic=0.8 magBalance=0.3 magDropouts=0.75 magStereo=1 space=0" },
        { "Hum & Hiss",          "Post",     "noise=0.5 noiseType=7 noiseFollow=0.0 wobble=0 distort=0.1 space=0 magnetic=0" },
        { "Dreamy Space",        "Guitar",   "noise=0.15 noiseType=9 wobble=0.4 wobStereo=1 wobMix=0.6 distort=0 space=0.6 spaceDecay=0.8 spacePredelay=60 spaceHi=6000 magnetic=0.1" },
        { "Lunar Transmission",  "Post",     "noise=0.45 noiseType=15 noisePost=1 wobble=0.2 wobBalance=0.6 distort=0.45 distType=3 digital=0.3 digBalance=0.7 space=0.08 magnetic=0.25 magDropouts=0.5 lowCut=300 highCut=3200 lowHard=1 highHard=1 toneMid=1 tone=0.35 width=0" },
        { "Faulty Wiring",       "Post",     "noise=0.35 noiseType=14 noiseFollow=0.3 wobble=0 distort=0.35 distType=4 space=0 magnetic=0.15 magDropouts=0.3 tone=0.1" },
    };
    return p;
}

void PatinaProcessor::applyValues (const String& values, const String& name, bool resetOthers)
{
    if (! suppressUndo) pushUndo();
    const ScopedValueSetter<bool> noUndo (suppressUndo, true);
    StringArray toks; toks.addTokens (values, " ", "");
    for (int i = 0; i < numSpecs(); ++i)                       // tout revient a la valeur par defaut...
    {
        float v = kSpecs[i].def; bool found = false;
        for (auto& t : toks)                                   // ...sauf ce que le preset precise
            if (t.upToFirstOccurrenceOf ("=", false, false) == kSpecs[i].id)
            { v = t.fromFirstOccurrenceOf ("=", false, false).getFloatValue(); found = true; }
        if (found || resetOthers) setParam (kSpecs[i].id, v);
    }
    presetName = name;
    presetDirty = false;
    presetCounter.fetch_add (1);
}

String PatinaProcessor::currentValuesString() const
{
    String s;
    for (int i = 0; i < numSpecs(); ++i) s << kSpecs[i].id << "=" << String (rawValue (kSpecs[i].id), 5) << " ";
    return s.trim();
}

//==============================================================================
void PatinaProcessor::resetMidiMap()
{
    for (int i = 0; i < maxControls; ++i) { ccMap[i].store (-1); ccLo[i].store (0); ccHi[i].store (127); }
}

PatinaProcessor::PatinaProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PatinaState", createLayout())
{
    jassert (numSpecs() <= maxControls);
    for (int i = 0; i < numSpecs(); ++i) pv[i] = apvts.getRawParameterValue (kSpecs[i].id);
    for (int i = 0; i < maxControls; ++i) { pendingValue[i].store (0.0f); pendingSet[i].store (false); }
    pMidiChan = apvts.getRawParameterValue ("midichan");
    pMomentary = apvts.getRawParameterValue ("ccmomentary");
    pBypass = apvts.getRawParameterValue ("bypass");
    bypassParam = dynamic_cast<AudioParameterBool*> (apvts.getParameter ("bypass"));
    presetName = factoryPresets()[0].name;
    resetMidiMap();
    // preset de demarrage choisi par l'utilisateur (clic droit > Presets > Set as startup preset)
    if (auto x = parseXML (startupPresetFile()))
    {
        const ScopedValueSetter<bool> noUndo (suppressUndo, true);
        applyValues (x->getStringAttribute ("values"), x->getStringAttribute ("name", "Startup"));
    }
    undoStack.clear(); redoStack.clear();
    addListener (this);
    startTimerHz (60);
}

PatinaProcessor::~PatinaProcessor() { removeListener (this); stopTimer(); }

bool PatinaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

void PatinaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.latencySamples());
}

//==============================================================================
void PatinaProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    if (inCh == 1 && outCh > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);   // mono -> stereo
    for (int c = jmax (inCh, 2); c < outCh; ++c) buffer.clear (c, 0, n);

    // ---- MIDI : learn, CC, program change (rien n'est envoye a l'hote d'ici : file videe par le timer)
    const int chan = (int) pMidiChan->load (std::memory_order_relaxed);
    const bool momentary = pMomentary->load (std::memory_order_relaxed) > 0.5f;
    const int nc = numSpecs();
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (chan != 0 && msg.getChannel() != chan) continue;
        if (msg.isProgramChange()) { pendingProgram.store (msg.getProgramChangeNumber()); continue; }
        if (! msg.isController()) continue;
        const int cc = msg.getControllerNumber(), v = msg.getControllerValue();
        const int lt = learnTarget.load();
        if (lt >= 0 && lt < nc && cc < 120)
        {
            for (int j = 0; j < nc; ++j)
                if (j != lt && ccMap[j].load() == cc) ccMap[j].store (-1);
            ccMap[lt].store (cc);
            ccLo[lt].store (v); ccHi[lt].store (v);          // la course se reapprend a partir d'ici
            switchWasHigh[lt] = v >= 64;
            lastLearned.store (lt); learnTarget.store (-1);
            continue;
        }
        for (int j = 0; j < nc; ++j)
        {
            if (ccMap[j].load() != cc) continue;
            float val;
            if (kSpecs[j].kind == kBool)
            {
                const bool high = v >= 64;
                if (momentary)
                {
                    if (high && ! switchWasHigh[j]) val = (pendingSet[j].load() ? pendingValue[j].load() : pv[j]->load()) > 0.5f ? 0.0f : 1.0f;
                    else { switchWasHigh[j] = high; continue; }
                }
                else val = high ? 1.0f : 0.0f;
                switchWasHigh[j] = high;
            }
            else
            {
                // pedale d'expression : course reellement atteinte apprise (0 et 100 % exacts meme si elle n'envoie que 2-116),
                // petites zones mortes aux butees
                int lo = ccLo[j].load(), hi = ccHi[j].load();
                if (v < lo) ccLo[j].store (lo = v);
                if (v > hi) ccHi[j].store (hi = v);
                float t = hi - lo >= 24 ? (float) (v - lo) / (float) (hi - lo) : v / 127.0f;
                val = jlimit (0.0f, 1.0f, (t - 0.015f) / 0.97f);
            }
            pendingValue[j].store (val); pendingSet[j].store (true);
        }
    }
    midi.clear();

    auto f = [this] (int i) { return (double) pv[i]->load (std::memory_order_relaxed); };   // aucun nom cherche ici (anti-gel v2)
    patina::Settings s;
    s.magnitude = f (i_magnitude);
    const int big[6] = { i_noise, i_wobble, i_distort, i_digital, i_space, i_magnetic };
    const int ons[6] = { i_noiseOn, i_wobbleOn, i_distortOn, i_digitalOn, i_spaceOn, i_magneticOn };
    const int flx[6] = { i_noiseFlux, i_wobFlux, i_distFlux, i_digFlux, i_spaceFlux, i_magFlux };
    for (int m = 0; m < 6; ++m) { s.amount[m] = f (big[m]); s.on[m] = f (ons[m]) > 0.5; s.flux[m] = f (flx[m]); }
    s.noiseType = (int) std::lround (f (i_noiseType)); s.noiseTone = f (i_noiseTone); s.noisePost = f (i_noisePost) > 0.5;
    s.noiseFollow = f (i_noiseFollow); s.noiseDuck = f (i_noiseDuck);
    s.wobBalance = f (i_wobBalance); s.wowRate = f (i_wowRate); s.flutterRate = f (i_flutterRate); s.wobStereo = f (i_wobStereo) > 0.5; s.wobMix = f (i_wobMix);
    s.distType = (int) std::lround (f (i_distType)); s.distLo = f (i_distLo); s.distHi = f (i_distHi); s.distMix = f (i_distMix);
    s.digBalance = f (i_digBalance); s.digLo = f (i_digLo); s.digHi = f (i_digHi); s.digCut = f (i_digCut) > 0.5; s.digSmooth = f (i_digSmooth); s.digMix = f (i_digMix);
    s.spaceDecay = f (i_spaceDecay); s.spaceLo = f (i_spaceLo); s.spaceHi = f (i_spaceHi); s.spacePredelay = f (i_spacePredelay) / 250.0; s.spaceStereo = f (i_spaceStereo) > 0.5;
    s.magBalance = f (i_magBalance); s.magStereo = f (i_magStereo) > 0.5; s.magRate = f (i_magRate); s.magDropouts = f (i_magDropouts);
    s.inputDb = f (i_inputGain); s.eqOn = f (i_eqOn) > 0.5; s.lowCut = f (i_lowCut); s.highCut = f (i_highCut);
    s.lowHard = f (i_lowHard) > 0.5; s.highHard = f (i_highHard) > 0.5; s.tone = f (i_tone); s.toneMid = f (i_toneMid) > 0.5;
    s.width = f (i_width); s.outputDb = f (i_outputGain);
    s.bypass = pBypass->load (std::memory_order_relaxed) > 0.5f;
    // focus : bornes dans le bon ordre meme si les deux poignees se croisent
    if (s.distLo > s.distHi) std::swap (s.distLo, s.distHi);
    if (s.digLo > s.digHi) std::swap (s.digLo, s.digHi);
    if (s.spaceLo > s.spaceHi) std::swap (s.spaceLo, s.spaceHi);
    if (s.lowCut > s.highCut) std::swap (s.lowCut, s.highCut);

    float* io[2] { buffer.getWritePointer (0), buffer.getWritePointer (jmin (1, outCh - 1)) };
    engine.process (io, jmin (2, outCh), n, s);
}

//==============================================================================
void PatinaProcessor::setParam (const String& id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void PatinaProcessor::timerCallback()
{
    const ScopedValueSetter<bool> noUndo (suppressUndo, true);    // le MIDI ne remplit pas l'historique
    for (int j = 0; j < numSpecs(); ++j)
        if (pendingSet[j].exchange (false))
        {
            if (auto* p = apvts.getParameter (kSpecs[j].id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (jlimit (0.0f, 1.0f, pendingValue[j].load()));
                p->endChangeGesture();
            }
            presetDirty = true;
        }
    const int pg = pendingProgram.exchange (-1);
    if (pg >= 0 && pg < getNumPrograms()) setCurrentProgram (pg);
}

//==============================================================================
int PatinaProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const String PatinaProcessor::getProgramName (int i)
{
    if (isPositiveAndBelow (i, (int) factoryPresets().size())) return factoryPresets()[(size_t) i].name;
    return {};
}

void PatinaProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, (int) factoryPresets().size())) return;
    currentProgram = i;
    applyValues (factoryPresets()[(size_t) i].values, factoryPresets()[(size_t) i].name);
}

//==============================================================================
File PatinaProcessor::userPresetFile()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
             .getChildFile (nhd::folderName()).getChildFile ("Patina").getChildFile ("user_presets.xml");
}

File PatinaProcessor::startupPresetFile() { return userPresetFile().getSiblingFile ("startup_preset.xml"); }

static std::unique_ptr<XmlElement> readUserPresets()
{
    auto f = PatinaProcessor::userPresetFile();
    if (f.existsAsFile())
        if (auto x = parseXML (f)) if (x->hasTagName ("PatinaUserPresets")) return x;
    return std::make_unique<XmlElement> ("PatinaUserPresets");
}

static void writeUserPresets (const XmlElement& x)
{
    auto f = PatinaProcessor::userPresetFile();
    f.getParentDirectory().createDirectory();
    x.writeTo (f);
}

// presets utilisateur (fichier partage par toutes les instances), tries par nom ; les anciens « slots » 1-9 sont repris tels quels
const std::vector<PatinaProcessor::UserPreset>& PatinaProcessor::userPresets (bool reload)
{
    if (reload || ! userCacheValid)
    {
        userCache.clear();
        auto x = readUserPresets();
        for (auto* e : x->getChildIterator())
        {
            auto n = e->getStringAttribute ("name").trim();
            if (n.isEmpty()) n = "User " + String (e->getIntAttribute ("slot", userCache.size() + 1));
            userCache.push_back ({ n, e->getStringAttribute ("values") });
        }
        std::sort (userCache.begin(), userCache.end(), [] (const UserPreset& a, const UserPreset& b) { return a.name.compareNatural (b.name) < 0; });
        userCacheValid = true;
    }
    return userCache;
}

bool PatinaProcessor::isUserPreset (const String& name) const
{
    for (auto& u : userCache) if (u.name.equalsIgnoreCase (name)) return true;
    return false;
}

bool PatinaProcessor::loadUserPreset (const String& name)
{
    for (auto& u : userPresets (true))
        if (u.name == name) { applyValues (u.values, u.name); return true; }
    return false;
}

void PatinaProcessor::saveUserPreset (const String& name)
{
    auto x = readUserPresets();
    for (int i = x->getNumChildElements(); --i >= 0;)
        if (x->getChildElement (i)->getStringAttribute ("name").trim().equalsIgnoreCase (name)) x->removeChildElement (x->getChildElement (i), true);
    auto* e = x->createNewChildElement ("Preset");
    e->setAttribute ("name", name);
    e->setAttribute ("values", currentValuesString());
    writeUserPresets (*x);
    userPresets (true);
    presetName = name;
    presetDirty = false;
}

void PatinaProcessor::deleteUserPreset (const String& name)
{
    auto x = readUserPresets();
    for (int i = x->getNumChildElements(); --i >= 0;)
        if (x->getChildElement (i)->getStringAttribute ("name").trim() == name) x->removeChildElement (x->getChildElement (i), true);
    writeUserPresets (*x);
    userPresets (true);
}

void PatinaProcessor::setStartupPreset()
{
    XmlElement x ("PatinaStartup");
    x.setAttribute ("name", presetName.isNotEmpty() ? presetName : String ("Startup"));
    x.setAttribute ("values", currentValuesString());
    startupPresetFile().getParentDirectory().createDirectory();
    x.writeTo (startupPresetFile());
}

void PatinaProcessor::clearStartupPreset() { startupPresetFile().deleteFile(); }

//==============================================================================
// Annuler / retablir : instantane de tous les reglages pris au debut de chaque geste (souris, clavier, preset)
void PatinaProcessor::audioProcessorParameterChangeGestureBegin (AudioProcessor*, int index)
{
    if (suppressUndo || index < 0 || index >= numSpecs()) return;
    if (! MessageManager::existsAndIsCurrentThread()) return;
    // molette / clics rapproches sur le meme reglage : un seul pas d'annulation
    const auto now = Time::getMillisecondCounterHiRes();
    const bool merge = index == lastUndoIndex && now - lastUndoMs < 600.0;
    lastUndoIndex = index; lastUndoMs = now;
    if (! merge) pushUndo();
}

void PatinaProcessor::pushUndo()
{
    auto v = currentValuesString();
    if (! undoStack.empty() && undoStack.back() == v) return;
    undoStack.push_back (v);
    if (undoStack.size() > 200) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool PatinaProcessor::undo()
{
    const auto cur = currentValuesString();
    while (! undoStack.empty() && undoStack.back() == cur) undoStack.pop_back();
    if (undoStack.empty()) return false;
    redoStack.push_back (cur);
    const auto v = undoStack.back(); undoStack.pop_back();
    const ScopedValueSetter<bool> noUndo (suppressUndo, true);
    const auto keep = presetName;
    applyValues (v, keep);
    presetDirty = true;
    return true;
}

bool PatinaProcessor::redo()
{
    if (redoStack.empty()) return false;
    const auto cur = currentValuesString();
    undoStack.push_back (cur);
    const auto v = redoStack.back(); redoStack.pop_back();
    const ScopedValueSetter<bool> noUndo (suppressUndo, true);
    const auto keep = presetName;
    applyValues (v, keep);
    presetDirty = true;
    return true;
}

//==============================================================================
void PatinaProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    for (int i = 0; i < numSpecs(); ++i)
    {
        xml->setAttribute ("cc_" + String (kSpecs[i].id), ccMap[i].load());
        if (ccMap[i].load() >= 0) xml->setAttribute ("ccr_" + String (kSpecs[i].id), String (ccLo[i].load()) + " " + String (ccHi[i].load()));
    }
    xml->setAttribute ("uiSize", uiSizeIdx.load());
    xml->setAttribute ("presetName", presetName);
    xml->setAttribute ("presetDirty", presetDirty.load());
    xml->setAttribute ("program", currentProgram);
    copyXmlToBinary (*xml, dest);
}

void PatinaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            for (int i = 0; i < numSpecs(); ++i)
            {
                ccMap[i].store (jlimit (-1, 127, xml->getIntAttribute ("cc_" + String (kSpecs[i].id), -1)));
                StringArray r; r.addTokens (xml->getStringAttribute ("ccr_" + String (kSpecs[i].id), "0 127"), " ", "");
                ccLo[i].store (jlimit (0, 127, r[0].getIntValue())); ccHi[i].store (jlimit (0, 127, r.size() > 1 ? r[1].getIntValue() : 127));
            }
            uiSizeIdx = jlimit (-1, 2, xml->getIntAttribute ("uiSize", -1));
            uiSizeIdx = -1;   // NINEHANDS_SIZE_SESSION : la fenetre rouvre a la taille par defaut du plugin (taille de l'instance gardee pendant la session seulement)
            presetName = xml->getStringAttribute ("presetName");
            currentProgram = xml->getIntAttribute ("program", 0);
            presetDirty = xml->getBoolAttribute ("presetDirty", presetName.isEmpty());
            if (presetName.isEmpty()) presetName = "Untitled";
            apvts.replaceState (ValueTree::fromXml (*xml));
            presetCounter.fetch_add (1);       // reouverture du projet : pas de ligne d'etat ni de « * »
            undoStack.clear(); redoStack.clear();
        }
}

AudioProcessorEditor* PatinaProcessor::createEditor() { return new PatinaEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PatinaProcessor(); }
