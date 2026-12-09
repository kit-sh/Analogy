#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UiParts.h"
#include "SynthLookAndFeel.h"
#include "OscPanel.h"
#include "Panels.h"
#include "PresetBar.h"

class AnalogyAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit AnalogyAudioProcessorEditor (AnalogyAudioProcessor&);
    ~AnalogyAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AnalogyAudioProcessor& processor;

    // LookAndFeel は子より先に宣言する（子より後に破棄されるように）
    SynthLookAndFeel lnf;

    OscPanel         osc1Panel   { processor, 0 };
    OscPanel         osc2Panel   { processor, 1 };
    FilterPanel      filterPanel { processor.apvts };
    LfoPanel         lfoPanel    { processor.apvts };
    EnvelopePanel    ampEnvPanel { processor.apvts, "Volume Envelope" };
    PerformancePanel perfPanel   { processor.apvts };

    // ヘッダー右上
    InlineSlider masterSlider { processor.apvts, "master_volume",   "Master (dB)" };
    InlineSlider bendSlider   { processor.apvts, "pitchbend_range", "Bend (st)" };
    PresetBar    presetBar    { processor.presetManager };

    juce::MidiKeyboardComponent keyboardComponent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalogyAudioProcessorEditor)
};