

#ifndef ANALOGY_OSCPANEL_H
#define ANALOGY_OSCPANEL_H

#endif //ANALOGY_OSCPANEL_H

#pragma once
#include "UiParts.h"
#include "PluginProcessor.h"
#include "WaveformView.h"

class OscPanel : public Panel
{
public:
    OscPanel (AnalogyAudioProcessor& proc, int index);   // index は 0 か 1
    void resized() override;

private:
    juce::ComboBox modelSelector;
    WaveformView   wave;
    KnobRow        knobs;

    // 必ず最後に宣言する
    std::unique_ptr<Apvts::ComboBoxAttachment> modelAtt;
};