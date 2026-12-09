#include "OscPanel.h"

OscPanel::OscPanel (AnalogyAudioProcessor& proc, int index)
    : Panel ("OSC " + juce::String (index + 1)),
      wave (proc, index)
{
    const juce::String id = "osc" + juce::String (index + 1) + "_";

    for (int i = 0; i < proc.availableModels.size(); ++i)
        modelSelector.addItem (proc.availableModels[i].getFileNameWithoutExtension(), i + 1);
    modelSelector.setTextWhenNothingSelected ("Model");
    addAndMakeVisible (modelSelector);
    addAndMakeVisible (wave);

    knobs.add (proc.apvts, id + "oct",   "Oct");
    knobs.add (proc.apvts, id + "pitch", "Pitch");
    knobs.add (proc.apvts, id + "fine",  "Fine");
    knobs.add (proc.apvts, id + "level", "Level");
    addAndMakeVisible (knobs);

    modelAtt = std::make_unique<Apvts::ComboBoxAttachment> (proc.apvts, id + "model", modelSelector);
}

void OscPanel::resized()
{
    auto c = content();
    // 上段：左にモデル選択、右に波形の窓
    auto top = c.removeFromTop (44);
    wave.setBounds (top.removeFromRight (80));
    top.removeFromRight (6);
    modelSelector.setBounds (top.withSizeKeepingCentre (top.getWidth(), 24));

    c.removeFromTop (6);
    knobs.setBounds (c);
}