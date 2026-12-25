#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PatinaEngine.h"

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

    // ----- presets (usine + utilisateur en nombre illimite, preset de demarrage)
    static const std::vector<FactoryPreset>& factoryPresets();
    juce::String presetName;                       // nom du dernier preset charge
    std::atomic<bool> presetDirty { false };       // reglages modifies depuis (affiche « * »)
    std::atomic<int> presetCounter { 0 };          // +1 a chaque chargement (preset, etat, annuler) : pas de ligne d'etat
    void applyValues (const juce::String& values, const juce::String& name, bool resetOthers = true);
    juce::String currentValuesString() const;
    struct UserPreset { juce::String name, values; };
    static juce::File userPresetFile();
    static juce::File startupPresetFile();
    const std::vector<UserPreset>& userPresets (bool reload = false);
    bool loadUserPreset (const juce::String& name);
    void saveUserPreset (const juce::String& name);
    void deleteUserPreset (const juce::String& name);
    bool isUserPreset (const juce::String& name) const;
    void setStartupPreset();                       // reglages actuels = ouverture des nouvelles instances
    void clearStartupPreset();
    bool hasStartupPreset() const { return startupPresetFile().existsAsFile(); }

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
    std::atomic<int> uiSizeIdx { -1 };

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
    std::vector<UserPreset> userCache; bool userCacheValid = false;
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
