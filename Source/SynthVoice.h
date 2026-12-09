#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <onnxruntime_cxx_api.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include "Constants.h"
#include "LFO.h"

class AnalogyAudioProcessor;

struct Oscillator {
    std::vector<float> table;
    double phase = 0.0;
    float note = 0.0f;
    float mix = 1.0f;
    double targetFrequency = 0.0;
    double currentFrequency = 0.0f;
    Ort::Session* session;
};


class SynthVoice
{
public:
    SynthVoice(AnalogyAudioProcessor& p);
    ~SynthVoice();

    void runInference(int oscIndex, std::vector<float>& table);

    void startNote(int midiNoteNumber, float velocity);

    void stopNote(int note);

    void stopAllNotes();

    void pitchWheel(float value);

    void modulationWheel(float value);


    void setCurrentPlaybackSampleRate (double newRate);

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples);

private:
    AnalogyAudioProcessor& processor;
    double currentIndex = 0.0;
    double phaseIncrement = 0.0;
    float currentVelocity = 1.0f;

    double currentSampleRate = 44100.0;

    bool wasHeld = false;

    bool snapFrequency = false;
    int baseNote = 60;



    std::vector<int> heldNotes;

    juce::ADSR adsr;
    juce::ADSR::Parameters adsrParams;
    juce::ADSR::Parameters lastParams;
    juce::ADSR filterADSR;
    juce::ADSR::Parameters filterADSRParams;
    juce::ADSR::Parameters fLastParams;

    juce::dsp::StateVariableTPTFilter<float> filter;

    int dbgCounter = 0;

    std::array<Oscillator, numOscs> oscs;
    LFO lfo;
    float lfoFade = 0.0f;
    int   lfoDelayCounter = 0;
    juce::SmoothedValue<float> pitchOnSmooth, cutoffOnSmooth, volumeOnSmooth;
    juce::SmoothedValue<float> bendSmoothed;
    double bendMod = 1.0;
    float  lastBendSemis = 0.0f;
};
