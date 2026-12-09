#include "PluginProcessor.h"

#include <dispatch/data.h>

#include "PluginEditor.h"
#include "SynthVoice.h"
#include "../../../../../../Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/System/Library/Frameworks/ApplicationServices.framework/Frameworks/PrintCore.framework/Headers/PMPrintingDialogExtensions.h"


AnalogyAudioProcessor::AnalogyAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      availableModels (scanModels()),
      apvts (*this, nullptr, "PARAMS", createParameterLayout(availableModels)),
      attackParam (param ("attack")),
      decayParam  (param ("decay")),
      sustainParam(param ("sustain")),
      releaseParam(param ("release")),
      cutoffParam   (param ("cutoff")),
      resonanceParam(param ("resonance")),
      lfoShapeParam(param("lfo_shape")),
      lfoRateParam(param("lfo_rate")),
      lfoDepthParam(param("lfo_depth")),
      lfoFadeParam(param("lfo_fade")),
      lfoDelayParam(param("lfo_delay")),
      lfoRetrig(param("lfo_retrig")),
      lfoPitch  (param ("lfo_pitch")),
      lfoCutoff (param ("lfo_cutoff")),
      lfoVolume    (param ("lfo_amp")),
      fAttackParam (param ("f_attack")),
      fDecayParam  (param ("f_decay")),
      fSustainParam(param ("f_sustain")),
      fReleaseParam(param ("f_release")),
      fDepthParam  (param ("f_depth")),
      glideCoefficient(param ("glide")),
      boostParam(param("boost")),
      boostOnParam(param("boost_on")),
      masterVolume   (param ("master_volume")),
      pitchBendRange (param ("pitchbend_range")),
      synth(*this)
{
  for (int k = 0; k < numOscs; ++k)
  {
    const juce::String id = "osc" + juce::String (k + 1) + "_";

    octParam[(size_t) k]    = apvts.getRawParameterValue (id + "oct");
    pitchParam[(size_t) k]  = apvts.getRawParameterValue (id + "pitch");
    fineParam[(size_t) k]   = apvts.getRawParameterValue (id + "fine");
    levelParam[(size_t) k]  = apvts.getRawParameterValue (id + "level");
    modelParams[(size_t) k] = apvts.getRawParameterValue (id + "model");

    jassert (octParam[(size_t) k] != nullptr && levelParam[(size_t) k] != nullptr);

    apvts.addParameterListener (id + "model", this);
  }

  loadModelsFromParams();
}

AnalogyAudioProcessor::~AnalogyAudioProcessor() {
  cancelPendingUpdate();
  apvts.removeParameterListener ("osc1_model", this);
  apvts.removeParameterListener ("osc2_model", this);
}

void AnalogyAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock) {
  synth.setCurrentPlaybackSampleRate(sampleRate);

  masterGain.reset(sampleRate, 0.02);
  masterGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(masterVolume.load(), -60.0f));
}

void AnalogyAudioProcessor::releaseResources() {
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool AnalogyAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
   && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
    return false;
  return true;
}
#endif

void AnalogyAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
  juce::ScopedNoDenormals noDenormals;
  buffer.clear();

  keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);

  int pos=0;
  for (const auto meta : midiMessages) {
    const int eventPos = meta.samplePosition;
    if (eventPos > pos) {
      synth.renderNextBlock(buffer, pos, eventPos - pos);
      pos = eventPos;
    }

    const auto msg = meta.getMessage();
    if (msg.isNoteOn()) {
      synth.startNote(msg.getNoteNumber(), msg.getFloatVelocity());
    } else if (msg.isNoteOff()) {
      synth.stopNote(msg.getNoteNumber());
    } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
      synth.stopAllNotes();
    } else if (msg.isPitchWheel()) {
      int rawValue = msg.getPitchWheelValue();
      float normalizedValue = (rawValue - 8192) / 8192.0f;
      synth.pitchWheel(normalizedValue);
    } else if (msg.isControllerOfType (1)) {
      // 0 ～ 127 の整数値を取得
      int modWheelValue = msg.getControllerValue();

      // 0.0f ～ 1.0f に正規化（LFOの深さやフィルタのカットオフ等に使いやすい形式）
      float normalizedValue = modWheelValue / 127.0f;
      synth.modulationWheel(normalizedValue);
    }
  }

  if (pos < buffer.getNumSamples()) {
    synth.renderNextBlock(buffer, pos, buffer.getNumSamples() - pos);
  }
}

bool AnalogyAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* AnalogyAudioProcessor::createEditor() { return new AnalogyAudioProcessorEditor (*this); }

const juce::String AnalogyAudioProcessor::getName() const { return JucePlugin_Name; }
bool AnalogyAudioProcessor::acceptsMidi() const { return true; }
bool AnalogyAudioProcessor::producesMidi() const { return false; }
bool AnalogyAudioProcessor::isMidiEffect() const { return false; }
double AnalogyAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int AnalogyAudioProcessor::getNumPrograms() { return 1; }
int AnalogyAudioProcessor::getCurrentProgram() { return 0; }
void AnalogyAudioProcessor::setCurrentProgram (int /*index*/) {}
const juce::String AnalogyAudioProcessor::getProgramName (int /*index*/) {
  return "Default";
}
void AnalogyAudioProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/) {}

void AnalogyAudioProcessor::getStateInformation (juce::MemoryBlock& destData) {
  if (auto xml = apvts.copyState().createXml())
    copyXmlToBinary (*xml, destData);
}
void AnalogyAudioProcessor::setStateInformation (const void* data, int sizeInBytes) {
  if (auto xml = getXmlFromBinary (data, sizeInBytes))
  {
    if (xml->hasTagName (apvts.state.getType()))
    {
      apvts.replaceState (juce::ValueTree::fromXml (*xml));
      triggerAsyncUpdate();
    }
  }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
  return new AnalogyAudioProcessor();
}

void AnalogyAudioProcessor::loadModel (int index, int oscIndex) {
  if (index < 0 || index >= availableModels.size()) return;

  std::string modelPathStr = availableModels[index].getFullPathName().toStdString();


  try {
    auto newSession = std::make_unique<Ort::Session>(env, modelPathStr.c_str(), Ort::SessionOptions{nullptr});
    const juce::ScopedLock sl(sessionLock);

    oscSessions[static_cast<size_t>(oscIndex)] = std::move(newSession);
    DBG("Successfully switched model to: " + availableModels[index].getFileName());
  } catch (const Ort::Exception& e) {
    DBG("Failed to load model: " << e.what());
  }
}

Ort::Session* AnalogyAudioProcessor::getSession (int oscIndex) {
  if (oscIndex < 0 || oscIndex >= (int) oscSessions.size()) return nullptr;
  return oscSessions[(size_t) oscIndex].get();
}

juce::AudioProcessorValueTreeState::ParameterLayout
AnalogyAudioProcessor::createParameterLayout(const juce::Array<juce::File>& models) {
  using Range = juce::NormalisableRange<float>;
  std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

  auto addFloat = [&p] (const juce::String& id, const juce::String& name, Range r, float def) {
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def));
  };
  auto addInt = [&p] (const juce::String& id, const juce::String& name, int lo, int hi, int def) {
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, lo, hi, def));
  };
  auto addBool = [&p] (const juce::String& id, const juce::String& name, bool def) {
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
  };

  // Volume Envelope
  addFloat ("attack",  "Attack",  Range (0.0f, 1.0f, 0.001f), 0.01f);
  addFloat ("decay",   "Decay",   Range (0.0f, 1.0f, 0.001f), 0.1f);
  addFloat ("sustain", "Sustain", Range (0.0f, 1.0f, 0.001f), 0.8f);
  addFloat ("release", "Release", Range (0.0f, 1.0f, 0.001f), 0.3f);

  // Filter
  Range cutoffRange (20.0f, 20000.0f, 1.0f);
  cutoffRange.setSkewForCentre (1000.0f);
  addFloat ("cutoff",    "Cutoff",    cutoffRange, 1000.0f);
  addFloat ("resonance", "Resonance", Range (0.1f, 1.0f, 0.01f), 1.0f);

  //LFO
  Range lfoRateRange (0.1f, 30.0f, 0.1f);
  lfoRateRange.setSkewForCentre (5.0f);
  addFloat ("lfo_rate", "LFO Rate", lfoRateRange, 5.0f);
  Range lfoDepthRange (0.0f, 1.0f, 0.001f);
  lfoDepthRange.setSkewForCentre (0.1f);
  addFloat ("lfo_depth", "LFO Depth", lfoDepthRange, 0.0f);
  addFloat("lfo_fade", "LFO Fade", Range(0.0f, 3.0f, 0.001f), 0.0f);
  addFloat("lfo_delay", "LFO Delay", Range(0.0f, 1.0f, 0.001f), 0.0f);

  addBool ("lfo_pitch",  "LFO > Pitch",  false);
  addBool ("lfo_cutoff", "LFO > Cutoff", false);
  addBool ("lfo_amp",    "LFO > Volume", false);


  // Filter Envelope
  addFloat ("f_attack",  "F Attack",  Range (0.0f, 1.0f, 0.001f), 0.01f);
  addFloat ("f_decay",   "F Decay",   Range (0.0f, 1.0f, 0.001f), 0.1f);
  addFloat ("f_sustain", "F Sustain", Range (0.0f, 1.0f, 0.001f), 0.8f);
  addFloat ("f_release", "F Release", Range (0.0f, 1.0f, 0.001f), 0.3f);
  addFloat ("f_depth",   "F Depth",   Range (-1.0f, 1.0f, 0.01f), 0.0f);

  // Glide
  addFloat ("glide", "Glide", Range (0.0f, 0.5f, 0.001f), 0.005f);

  addFloat("boost", "Boost", Range (0.0f, 2.0f, 0.01f), 1.0f);
  addBool ("boost_on",    "Boost On", false);

  Range masterRange (-60.0f, 6.0f, 0.1f);
  masterRange.setSkewForCentre (-12.0f);
  addFloat ("master_volume", "Master Volume", masterRange, 0.0f);

  addInt ("pitchbend_range", "Pitch Bend Range", 0, 24, 2);

  juce::StringArray modelNames;
  for (const auto& f : models)
    modelNames.add (f.getFileNameWithoutExtension());

  while (modelNames.size() < 2)
    modelNames.add ("(none)");


  for (int k = 1; k <= numOscs; ++k) {
    const juce::String id = "osc" + juce::String (k) + "_";
    const juce::String nm = "Osc" + juce::String (k) + " ";

    addInt   (id + "oct",   nm + "Octave", -2, 2, 0);
    addInt   (id + "pitch", nm + "Pitch",  -12, 12, 0);
    addInt   (id + "fine",  nm + "Fine",   -200, 200, 0);
    addFloat (id + "level", nm + "Level",  Range (0.0f, 1.0f, 0.01f), k == 1 ? 1.0f : 0.0f);

    p.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { id + "model", 1 }, nm + "Model", modelNames, 0));
  }

  p.push_back(std::make_unique<juce::AudioParameterChoice> (
      juce::ParameterID{"lfo_shape", 1}, "LFO Shape", juce::StringArray{"Sine", "Triangle", "Saw", "Square"}, 0));

  p.push_back(std::make_unique<juce::AudioParameterBool> (
    juce::ParameterID {"lfo_retrig", 1}, "LFO Key Sync", false));

  return { p.begin(), p.end() };
}

juce::Array<juce::File> AnalogyAudioProcessor::scanModels() {
  juce::Array<juce::File> candidates;

  #ifdef MODELS_DIR_DEV
    candidates.add (juce::File (MODELS_DIR_DEV));
  #endif


  auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
  candidates.add (exe.getParentDirectory().getParentDirectory()
                     .getChildFile ("Resources").getChildFile ("Models"));


  for (const auto& dir : candidates)
  {
    auto models = dir.findChildFiles (juce::File::findFiles, false, "*.onnx");

    if (! models.isEmpty())
    {
      std::sort (models.begin(), models.end(),
                 [] (const juce::File& a, const juce::File& b)
                 { return a.getFileName().compareNatural (b.getFileName()) < 0; });
      return models;
    }
  }
  return {};
}

void AnalogyAudioProcessor::parameterChanged (const juce::String&, float)
{
  triggerAsyncUpdate();
}

void AnalogyAudioProcessor::handleAsyncUpdate()
{
  loadModelsFromParams();
}

void AnalogyAudioProcessor::loadModelsFromParams()
{
  for (int k = 0; k < 2; ++k) {
    const int idx = (int) modelParams[(size_t) k]->load();
    if (idx != loadedModelIndex[(size_t) k]) {
      loadedModelIndex[(size_t) k] = idx;
      loadModel (idx, k);
    }
  }
}

void AnalogyAudioProcessor::publishWave (int osc, const std::vector<float>& table)
{
  const juce::SpinLock::ScopedTryLockType lock (waveLock);

  if (lock.isLocked() && osc >= 0 && osc < numOscs && (int) table.size() == waveTableSize)
    std::copy (table.begin(), table.end(), waveData[(size_t) osc].begin());
}

void AnalogyAudioProcessor::copyWave (int osc, std::array<float, waveTableSize>& dest) const
{
  const juce::SpinLock::ScopedLockType lock (waveLock);
  dest = waveData[(size_t) osc];
}