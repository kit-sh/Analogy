#include "SynthVoice.h"

#include <bsm/audit.h>

#include "PluginProcessor.h"

SynthVoice::SynthVoice(AnalogyAudioProcessor& p)
    : processor (p)
{
    for (size_t i = 0; i < oscs.size(); ++i) {
        oscs[i].table.resize(2048, 0.0f);
    }

    adsrParams.attack = 0.01f;
    adsrParams.decay = 0.1f;
    adsrParams.sustain = 0.8f;
    adsrParams.release = 0.3f;
    adsr.setParameters(adsrParams);

    filterADSRParams.attack = 0.5f;
    filterADSRParams.decay = 0.1f;
    filterADSRParams.sustain = 0.8f;
    filterADSRParams.release = 0.3f;
    filterADSR.setParameters(filterADSRParams);
}

SynthVoice::~SynthVoice(){}


void SynthVoice::setCurrentPlaybackSampleRate(double sampleRate) {
    if (sampleRate <= 0.0) return;

    adsr.setSampleRate(sampleRate);
    filterADSR.setSampleRate(sampleRate);
    lfo.prepare(sampleRate);

    for (auto* sv : { &pitchOnSmooth, &cutoffOnSmooth, &volumeOnSmooth })
        sv->reset (sampleRate, 0.01);
    pitchOnSmooth.setCurrentAndTargetValue (1.0f);
    cutoffOnSmooth.setCurrentAndTargetValue (1.0f);
    volumeOnSmooth.setCurrentAndTargetValue (1.0f);

    bendSmoothed.reset (sampleRate, 0.005);
    bendSmoothed.setCurrentAndTargetValue (0.0f);

    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = 512;
    spec.numChannels = 1;
    filter.prepare(spec);
    filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);

    adsr.reset();
    filter.reset();
}

void SynthVoice::runInference(int oscIndex, std::vector<float> &table) {
    std::vector<float> inputData = {0.0f, currentVelocity};
    std::vector<int64_t> inputShape = {1,2};

    auto memoryInfo = Ort::MemoryInfo::CreateCpu(OrtDeviceAllocator, OrtMemTypeCPU);

    Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
        memoryInfo,
        inputData.data(),
        inputData.size(),
        inputShape.data(),
        inputShape.size());

    const char* inputNames[] = {"input_params"};
    const char* outputNames[] = {"waveform"};

    const juce::ScopedLock sl(processor.sessionLock);

    if (auto* session = processor.getSession(oscIndex)) {
        auto out = session->Run(Ort::RunOptions{nullptr},
                                inputNames, &inputTensor, 1,
                                outputNames, 1);
        float* floatArray = out[0].GetTensorMutableData<float>();
        table.assign(floatArray, floatArray+2048);
    }
}

void SynthVoice::startNote(int midiNoteNumber, float velocity) {
    wasHeld = !heldNotes.empty();

    float boost = processor.boostParam.load();
    bool boost_on  = processor.boostOnParam.load()  > 0.5f;


    std::erase(heldNotes, midiNoteNumber);
    heldNotes.push_back(midiNoteNumber);

    baseNote = midiNoteNumber;

    if (boost_on) {
        currentVelocity = velocity * boost;
    }else {
        currentVelocity = velocity;
    }


    for (size_t i = 0; i < oscs.size(); ++i) {
        oscs[i].session = processor.getSession(i);
        runInference(i,oscs[i].table);
        processor.publishWave (static_cast<int> (i), oscs[i].table);
        if (!wasHeld) {
            oscs[i].currentFrequency = oscs[i].targetFrequency;
        }
    }

    if (!wasHeld) {
        adsr.noteOn();
        filterADSR.noteOn();
        snapFrequency = true;
        lfoFade = 0.0f;
        lfoDelayCounter = static_cast<int>(processor.lfoDelayParam.load() * currentSampleRate);
    }

    if (!wasHeld && processor.lfoRetrig.load() > 0.5f)
        lfo.resetPhase();
}

void SynthVoice::stopNote(int note) {
    std::erase(heldNotes, note);

    if (heldNotes.empty()) {
        adsr.noteOff();
        filterADSR.noteOff();
    } else {
        for (size_t i = 0; i < oscs.size(); ++i) {
            oscs[i].targetFrequency = juce::MidiMessage::getMidiNoteInHertz(heldNotes.back());
        }

    }
}

void SynthVoice::stopAllNotes() {
    heldNotes.clear();
    adsr.noteOff();
    filterADSR.noteOff();
}

void SynthVoice::pitchWheel(float value) {
    bendSmoothed.setTargetValue(value);
}

void SynthVoice::modulationWheel(float value) {
    processor.lfoDepthParam.store(value);
}


void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) {
    lfo.setRate(processor.lfoRateParam.load());
    pitchOnSmooth.setTargetValue  (processor.lfoPitch.load()  > 0.5f ? 1.0f : 0.0f);
    cutoffOnSmooth.setTargetValue (processor.lfoCutoff.load() > 0.5f ? 1.0f : 0.0f);
    volumeOnSmooth.setTargetValue    (processor.lfoVolume.load()    > 0.5f ? 1.0f : 0.0f);
    processor.masterGain.setTargetValue (juce::Decibels::decibelsToGain (processor.masterVolume.load(), -60.0f));
    const float bendRange = processor.pitchBendRange.load();
    if (!adsr.isActive()) return;
    for (const auto& o : oscs) {
        if (o.table.empty()) return;
    }

    std::array<float, numOscs> level {};
    float levelSum = 0.0f;
    for (size_t i = 0; i < oscs.size(); ++i) {
        level[i] = processor.levelParam[i]->load();
        if (oscs[i].table.empty())
            level[i] = 0.0f;
        levelSum += level[i];
    }

    if (!heldNotes.empty())
        baseNote = heldNotes.back();

    auto frequency = juce::MidiMessage::getMidiNoteInHertz(heldNotes.back());

    auto sampleRate = currentSampleRate;
    const int tableSize = 2048;

    const int shapeIndex = juce::jlimit(0, 4, juce::roundToInt(processor.lfoShapeParam.load()));
    lfo.setShape(static_cast<LFO::Shape>(shapeIndex));

    const float fade = processor.lfoFadeParam.load();
    const float fadeInc  = 1.0f / (fade* static_cast<float>(sampleRate));


    for (size_t i = 0; i < oscs.size(); ++i) {

        const int oct   = (int) processor.octParam[i]->load();
        const int pitch = (int) processor.pitchParam[i]->load();
        const int fine  = (int) processor.fineParam[i]->load();
        const float lv  = processor.levelParam[i]->load();

        float totalSemitones = (oct * 12.0f) + pitch + (fine / 100.0f);

        oscs[i].note = baseNote + totalSemitones;

        oscs[i].targetFrequency = 440.0f * std::pow(2.0f, (oscs[i].note - 69.0f) / 12.0f);
        if (snapFrequency) { oscs[i].currentFrequency = oscs[i].targetFrequency; }
    }
    snapFrequency = false;


    juce::ADSR::Parameters params;
    params.attack = juce::jmax (0.001f, processor.attackParam.load());;
    params.decay = juce::jmax (0.001f, processor.decayParam.load());;
    params.sustain = processor.sustainParam.load();
    params.release = juce::jmax (0.001f, processor.releaseParam.load());

    if (params.attack  != lastParams.attack  || params.decay   != lastParams.decay
     || params.sustain != lastParams.sustain || params.release != lastParams.release)
    {
        adsr.setParameters(params);
        lastParams = params;
    }

    juce::ADSR::Parameters fParams;
    fParams.attack = juce::jmax (0.001f, processor.fAttackParam.load());;
    fParams.decay = juce::jmax (0.001f, processor.fDecayParam.load());;
    fParams.sustain = processor.fSustainParam.load();
    fParams.release = juce::jmax (0.001f, processor.fReleaseParam.load());

    if (fParams.attack  != fLastParams.attack  || fParams.decay   != fLastParams.decay
     || fParams.sustain != fLastParams.sustain || fParams.release != fLastParams.release)
    {
        filterADSR.setParameters(fParams);
        fLastParams = fParams;
    }
    float filterDepth = processor.fDepthParam.load();



    float baseCutoff = processor.cutoffParam.load();
    filter.setResonance(processor.resonanceParam.load());
    const float maxModHz = 12000.0f;


    for (int sample = 0; sample < numSamples; ++sample)
    {
        float sampleValue = 0.0f;
        float glideCoeff = processor.glideCoefficient.load();
        float master = processor.masterGain.getNextValue();

        const float bendSemis = bendSmoothed.getNextValue() * bendRange;
        if (bendSemis != lastBendSemis)
        {
            bendMod = std::pow (2.0, bendSemis / 12.0);
            lastBendSemis = bendSemis;
        }

        if (lfoDelayCounter > 0)
            --lfoDelayCounter;
        else
            lfoFade = juce::jmin (1.0f, lfoFade + fadeInc);

        const float l = lfo.getNextSample();

        const float pitchOn  = pitchOnSmooth.getNextValue();
        const float cutoffOn = cutoffOnSmooth.getNextValue();
        const float volumeOn    = volumeOnSmooth.getNextValue();

        const float depth = processor.lfoDepthParam.load();
        const float pitchDepthSemis = depth * lfoPitchMaxSemis * pitchOn;
        const float cutoffDepth = depth * lfoCutoffMaxOctaves * cutoffOn;
        const float volumeDepth = depth * lfoFade * volumeOn;
        const double pitchMod = std::pow (2.0, l * lfoFade * pitchDepthSemis / 12.0);
        const double cutoffMod = std::pow(2.0, l * lfoFade * cutoffDepth);
        float volumeMod = 1.0f - volumeDepth * (l * 0.5f + 0.5f);
        volumeMod *= volumeMod;



        for (size_t i = 0; i < oscs.size(); ++i) {
            if (glideCoeff < 0.001f || !wasHeld) {
                oscs[i].currentFrequency = oscs[i].targetFrequency;
            } else {
                glideCoeff = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * (1.0f / (glideCoeff * sampleRate)));
                oscs[i].currentFrequency += (oscs[i].targetFrequency - oscs[i].currentFrequency) * glideCoeff;
            }
            double phaseDelta = (oscs[i].currentFrequency * pitchMod * 2048.0 * bendMod) / sampleRate;

            int index1 = static_cast<int>(oscs[i].phase);
            int index2 = (index1 + 1) % tableSize;
            float frac = static_cast<float>(oscs[i].phase - index1);

            sampleValue += (oscs[i].table[index1] * (1.0f - frac) + oscs[i].table[index2] * frac) * level[i];


            oscs[i].phase += phaseDelta;
            while (oscs[i].phase >= 2048.0) {
                oscs[i].phase -= 2048.0;
            }
        }

        float envelopeValue = adsr.getNextSample();

        if ((sample & 15) == 0) {
            float filterEnvelopeValue = filterADSR.getNextSample();
            float cutoff = baseCutoff + filterEnvelopeValue * maxModHz * filterDepth;
            cutoff *= cutoffMod;
            cutoff = juce::jlimit (20.0f, static_cast<float>(sampleRate * 0.45f), cutoff);
            filter.setCutoffFrequency(cutoff);
        }

        float filteredSample = filter.processSample(0, sampleValue);

        if (!adsr.isActive()) {
            break;
        }

        float finalGain = std::sqrt(currentVelocity) * envelopeValue * 0.5f;

        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel) {
            outputBuffer.addSample(channel, startSample + sample, filteredSample * finalGain * volumeMod * master);
        }


    }
}