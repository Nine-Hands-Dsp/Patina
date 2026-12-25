#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PatinaEngine.h"
#include "NineHandsPresets.h"
#include "NineHandsSize.h"

namespace pui
{
// PATINA : facade de 960 x 650 unites. Ouverture par defaut 960 x 650 (« 60 % », = taille minimale),
// 75 % = 1200 x 813, 100 % = 1600 x 1083, jusqu'a 150 % (1625 px de haut).
constexpr int heightDefault = 650, height75 = 813, height100 = 1083, heightMax = 1625;
}

struct FactoryPreset { const char* name; const char* category; const char* values; };

class PatinaProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorListener,
                        private juce::Timer
{
public:
    PatinaProcessor();
    ~PatinaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Patina"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ----- reglages de la facade (ordre du MIDI Learn)
    enum Kind { kFloat, kBool, kChoice };
    struct Spec { const char* id; const char* name; Kind kind; float min, max, def; bool logScale; int unit; };
    enum Unit { uPct, uDb, uHz, uMs, uBipolar, uWidth, uChoice, uOnOff, uBalance };
    static int numSpecs();
    static const Spec& spec (int i);
    static int specIndex (const juce::String& id);
    static juce::String valueText (int i, float plain);

    // ----- presets (usine, dossier choisi, preset de demarrage)
    static const std::vector<FactoryPreset>& factoryPresets();
    std::atomic<int> currentPreset { 0 };    // 0.. usine, puis userIndex / editedIndex de NineHandsPresets.h
    std::atomic<int> presetCounter { 0 };          // +1 a chaque chargement (preset, etat, annuler) : pas de ligne d'etat
    NineHandsPresets::Library presets { JucePlugin_Name, [this] (juce::XmlElement& x) { writePreset (x); }, [this] (const juce::XmlElement& x) { readPreset (x); },
                                        [this] { currentPreset = NineHandsPresets::userIndex; ++presetCounter; }, [] (NineHandsPresets::Library& l) { importOld (l); } };
    void applyValues (const juce::String& values, bool resetOthers = true);
    void writePreset (juce::XmlElement&) const;        // presets du dossier choisi (NineHandsPresets.h)
    void readPreset (const juce::XmlElement&);
    static void importOld (NineHandsPresets::Library&);        // presets utilisateur des versions precedentes (par nom ou User 1-9)
    juce::String currentValuesString() const;
    static juce::File startupPresetFile();
    void setStartupPreset();                       // reglages actuels = ouverture des nouvelles instances
    void clearStartupPreset();
    bool hasStartupPreset() const { return startupPresetFile().existsAsFile(); }
    void notePreset (const juce::String& name);    // nom affiche : preset d'usine, ou preset du dossier

    // ----- annuler / retablir (reglages faits a la souris, au clavier, presets ; pas l'automation de l'hote)
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    bool undo();
    bool redo();
    void pushUndo();

    // ----- MIDI Learn (aucun CC par defaut)
    static constexpr int maxControls = 64;
    std::atomic<int> ccMap[maxControls];
    std::atomic<int> ccLo[maxControls], ccHi[maxControls];   // course reellement envoyee par la pedale (apprise)
    std::atomic<int> learnTarget { -1 }, lastLearned { -1 };
    void resetMidiMap();
    NineHandsSize::OwnSize ownSize;          // taille choisie pour cette fenêtre, enregistrée avec le projet

    float rawValue (const char* id) const { return apvts.getRawParameterValue (id)->load (std::memory_order_relaxed); }
    void setParam (const juce::String& id, float plain);
    patina::Engine::Vis& vis() { return engine.vis; }

    juce::AudioParameterBool* bypassParam = nullptr;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

private:
    void timerCallback() override;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override;
    std::vector<juce::String> undoStack, redoStack;
    bool suppressUndo = false;
    int lastUndoIndex = -1; double lastUndoMs = 0.0;
    std::atomic<float>* pv[maxControls] {};
    std::atomic<float>* pMidiChan = nullptr, *pMomentary = nullptr, *pBypass = nullptr;

    patina::Engine engine;
    int currentProgram = 0;

    // MIDI (thread audio) -> parametres (thread de messages, timer 60 Hz) : anti-gel v2
    std::atomic<float> pendingValue[maxControls];
    std::atomic<bool> pendingSet[maxControls];
    std::atomic<int> pendingProgram { -1 };
    bool switchWasHigh[maxControls] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatinaProcessor)
};
