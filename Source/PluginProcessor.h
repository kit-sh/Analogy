#pragma once

#if defined (__APPLE__)
 #include <dispatch/dispatch.h>
#endif

#include <juce_audio_processors/juce_audio_processors.h>

#include "../lib/onnxruntime/include/onnxruntime_cxx_api.h"
#include "SynthVoice.h"
#include "PresetManager.h"


class AnalogyAudioProcessor : public juce::AudioProcessor,
                                private juce::AudioProcessorValueTreeState::Listener,
                                private juce::AsyncUpdater
{
public:
    AnalogyAudioProcessor();
    ~AnalogyAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    #endif
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::MidiKeyboardState keyboardState;

    Ort::Session* getSession(int oscIndex) const {
        if (oscIndex >= 0 && oscIndex < 2) return oscSessions[oscIndex].get();
        return nullptr;
    }

    static juce::Array<juce::File> scanModels();

    juce::Array<juce::File> availableModels;

    void loadModel(int index, int oscIndex);
    juce::CriticalSection sessionLock;

    Ort::Session* getSession(int oscIndex);

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout(const juce::Array<juce::File>& models);

    void parameterChanged (const juce::String&, float) override;
    void handleAsyncUpdate() override;
    void loadModelsFromParams();

    void publishWave (int osc, const std::vector<float>& table);
    void copyWave (int osc, std::array<float, waveTableSize>& dest) const;

    std::array<std::atomic<float>*, numOscs> octParam {};
    std::array<std::atomic<float>*, numOscs> pitchParam {};
    std::array<std::atomic<float>*, numOscs> fineParam {};
    std::array<std::atomic<float>*, numOscs> levelParam {};

    std::array<std::atomic<float>*, numOscs> modelParams {};
    std::array<int, numOscs> loadedModelIndex { -1, -1 };


    std::atomic<float>& attackParam;
    std::atomic<float>& decayParam;
    std::atomic<float>& sustainParam;
    std::atomic<float>& releaseParam;

    std::atomic<float>& cutoffParam;
    std::atomic<float>& resonanceParam;

    std::atomic<float>& lfoShapeParam;
    std::atomic<float>& lfoRateParam;
    std::atomic<float>& lfoDepthParam;
    std::atomic<float>& lfoFadeParam;
    std::atomic<float>& lfoDelayParam;
    std::atomic<float>& lfoRetrig;
    std::atomic<float>& lfoPitch;
    std::atomic<float>& lfoCutoff;
    std::atomic<float>& lfoVolume;

    std::atomic<float>& fAttackParam;
    std::atomic<float>& fDecayParam;
    std::atomic<float>& fSustainParam;
    std::atomic<float>& fReleaseParam;
    std::atomic<float>& fDepthParam;

    std::atomic<float>& glideCoefficient;
    std::atomic<float>& boostParam;
    std::atomic<float>& boostOnParam;

    std::atomic<float>& masterVolume;
    std::atomic<float>& pitchBendRange;
    juce::SmoothedValue<float> masterGain;

    PresetManager presetManager { apvts, availableModels, [this] { triggerAsyncUpdate(); } };




private:
    std::atomic<float>& param (const char* id) { return *apvts.getRawParameterValue (id); }

    Ort::Env env {ORT_LOGGING_LEVEL_WARNING, "AnalogySynth"};

    std::array<std::unique_ptr<Ort::Session>, 2> oscSessions = {nullptr};

    SynthVoice synth { *this };

    std::array<std::array<float, waveTableSize>, numOscs> waveData {};
    mutable juce::SpinLock waveLock;



    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalogyAudioProcessor)


};

