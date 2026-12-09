#pragma once
#include "UiParts.h"


#ifndef ANALOGY_PANELS_H
#define ANALOGY_PANELS_H

#endif //ANALOGY_PANELS_H



//==============================================================================
// ボリュームエンベロープ（ADSR 4つ）
class EnvelopePanel : public Panel
{
public:
    EnvelopePanel (Apvts& apvts, const juce::String& title) : Panel (title)
    {
        knobs.add (apvts, "attack",  "Attack");
        knobs.add (apvts, "decay",   "Decay");
        knobs.add (apvts, "sustain", "Sustain");
        knobs.add (apvts, "release", "Release");
        addAndMakeVisible (knobs);
    }

    void resized() override { knobs.setBounds (content()); }

private:
    KnobRow knobs;
};

//==============================================================================
// フィルター本体（Cutoff / Resonance）と、フィルターエンベロープを1つの枠にまとめる
class FilterPanel : public Panel
{
public:
    explicit FilterPanel (Apvts& apvts) : Panel ("Filter")
    {
        filterKnobs.add (apvts, "cutoff",    "Cutoff");
        filterKnobs.add (apvts, "resonance", "Resonance");

        envKnobs.add (apvts, "f_attack",  "Attack");
        envKnobs.add (apvts, "f_decay",   "Decay");
        envKnobs.add (apvts, "f_sustain", "Sustain");
        envKnobs.add (apvts, "f_release", "Release");
        envKnobs.add (apvts, "f_depth",   "Env Amt");

        addAndMakeVisible (filterKnobs);
        addAndMakeVisible (envKnobs);
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setColour (ui::panelOutline);
        g.fillRect (separator.withSizeKeepingCentre (1, juce::jmax (0, separator.getHeight() - 20)));
    }

    void resized() override
    {
        auto c = content();

        // つまみ7個ぶんの幅を揃える（左2個 + 区切り + 右5個）
        const int knobW = (c.getWidth() - 12) / 7;

        filterKnobs.setBounds (c.removeFromLeft (knobW * 2));
        separator = c.removeFromLeft (12);
        envKnobs.setBounds (c);
    }

private:
    KnobRow filterKnobs, envKnobs;
    juce::Rectangle<int> separator;
};

//==============================================================================
// LFO
class LfoPanel : public Panel
{
public:
    explicit LfoPanel (Apvts& apvts) : Panel ("LFO")
    {
        // 波形の一覧はパラメーター側から取る（GUIとの食い違いを防ぐ）
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("lfo_shape")))
            shapeBox.addItemList (choice->choices, 1);
        else
            shapeBox.addItemList ({ "Sine", "Triangle", "Saw", "Square" }, 1);

        applyLabel.setText ("Apply to:", juce::dontSendNotification);

        knobs.add (apvts, "lfo_rate",  "Rate");
        knobs.add (apvts, "lfo_depth", "Depth");
        knobs.add (apvts, "lfo_fade",  "Fade");
        knobs.add (apvts, "lfo_delay", "Delay");

        addAndMakeVisible (shapeBox);
        addAndMakeVisible (retrigBtn);
        addAndMakeVisible (applyLabel);
        addAndMakeVisible (pitchBtn);
        addAndMakeVisible (cutoffBtn);
        addAndMakeVisible (ampBtn);
        addAndMakeVisible (knobs);

        shapeAtt  = std::make_unique<ComboBoxAtt> (apvts, "lfo_shape",  shapeBox);
        retrigAtt = std::make_unique<ButtonAtt>   (apvts, "lfo_retrig", retrigBtn);
        pitchAtt  = std::make_unique<ButtonAtt>   (apvts, "lfo_pitch",  pitchBtn);
        cutoffAtt = std::make_unique<ButtonAtt>   (apvts, "lfo_cutoff", cutoffBtn);
        ampAtt    = std::make_unique<ButtonAtt>   (apvts, "lfo_amp",    ampBtn);
    }

    void resized() override
    {
        auto c = content();

        // 上段：波形の選択 + Key Sync
        auto top = c.removeFromTop (24);
        retrigBtn.setBounds (top.removeFromRight (96));
        shapeBox.setBounds (top.removeFromLeft (juce::jmin (150, top.getWidth())));
        c.removeFromTop (4);

        // 下段：行き先のチェックボックス
        auto bottom = c.removeFromBottom (24);
        c.removeFromBottom (2);
        applyLabel.setBounds (bottom.removeFromLeft (66));
        const int w = bottom.getWidth() / 3;
        pitchBtn.setBounds  (bottom.removeFromLeft (w));
        cutoffBtn.setBounds (bottom.removeFromLeft (w));
        ampBtn.setBounds    (bottom);

        // 中段：つまみ
        knobs.setBounds (c);
    }

private:
    using ComboBoxAtt = Apvts::ComboBoxAttachment;
    using ButtonAtt   = Apvts::ButtonAttachment;

    juce::ComboBox     shapeBox;
    juce::ToggleButton retrigBtn  { "Key Sync" };
    juce::Label        applyLabel;
    juce::ToggleButton pitchBtn   { "Pitch" };
    juce::ToggleButton cutoffBtn  { "Cutoff" };
    juce::ToggleButton ampBtn     { "Volume" };
    KnobRow            knobs;

    // 必ず最後に宣言する
    std::unique_ptr<ComboBoxAtt> shapeAtt;
    std::unique_ptr<ButtonAtt>   retrigAtt, pitchAtt, cutoffAtt, ampAtt;
};

//==============================================================================
// Glide と Boost
class PerformancePanel : public Panel
{
public:
    explicit PerformancePanel (Apvts& apvts) : Panel ("Glide / Boost")
    {
        knobs.add (apvts, "glide", "Glide");
        knobs.add (apvts, "boost", "Boost");

        addAndMakeVisible (knobs);
        addAndMakeVisible (boostOn);

        boostOnAtt = std::make_unique<Apvts::ButtonAttachment> (apvts, "boost_on", boostOn);
    }

    void resized() override
    {
        auto c = content();
        auto t = c.removeFromRight (100);
        boostOn.setBounds (t.withSizeKeepingCentre (100, 24));
        knobs.setBounds (c);
    }

private:
    KnobRow            knobs;
    juce::ToggleButton boostOn { "Boost On" };

    // 必ず最後に宣言する
    std::unique_ptr<Apvts::ButtonAttachment> boostOnAtt;
};