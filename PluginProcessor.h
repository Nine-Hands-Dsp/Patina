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

    // ----- presets
    static const std::vector<FactoryPreset>& factoryPresets();
    juce::String presetName;
    std::atomic<int> presetCounter { 0 };
    void applyValues (const juce::String& values, const juce::String& name);
    static juce::File userPresetFile();
    juce::String userPresetName (int slot) const;
    bool loadUserPreset (int slot);
    void saveUserPreset (int slot, const juce::String& name);
    juce::String currentValuesString() const;

    // ----- MIDI Learn (aucun CC par defaut)
    static constexpr int maxControls = 64;
    std::atomic<int> ccMap[maxControls];
    std::atomic<int> learnTarget { -1 }, lastLearned { -1 };
    void resetMidiMap();
    std::atomic<int> uiSizeIdx { -1 };

    float rawValue (const char* id) const { return apvts.getRawParameterValue (id)->load (std::memory_order_relaxed); }
    void setParam (const juce::String& id, float plain);
    patina::Engine::Vis& vis() { return engine.vis; }

private:
    void timerCallback() override;
    std::atomic<float>* pv[maxControls] {};
    std::atomic<float>* pMidiChan = nullptr, *pMomentary = nullptr;

    patina::Engine engine;
    int currentProgram = 0;

    // MIDI (thread audio) -> parametres (thread de messages, timer 60 Hz) : anti-gel v2
    std::atomic<float> pendingValue[maxControls];
    std::atomic<bool> pendingSet[maxControls];
    std::atomic<int> pendingProgram { -1 };
    bool switchWasHigh[maxControls] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatinaProcessor)
};
