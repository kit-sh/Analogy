#include "PluginEditor.h"

AnalogyAudioProcessorEditor::AnalogyAudioProcessorEditor (AnalogyAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      keyboardComponent (processor.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (osc1Panel);
    addAndMakeVisible (osc2Panel);
    addAndMakeVisible (filterPanel);
    addAndMakeVisible (lfoPanel);
    addAndMakeVisible (ampEnvPanel);
    addAndMakeVisible (perfPanel);
    addAndMakeVisible (masterSlider);
    addAndMakeVisible (bendSlider);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (keyboardComponent);

    // セクションごとの色（パネルの中身が出来てから呼ぶ）
    osc1Panel.setAccent   (ui::oscColour);
    osc2Panel.setAccent   (ui::oscColour);
    filterPanel.setAccent (ui::filterColour);
    lfoPanel.setAccent    (ui::lfoColour);
    ampEnvPanel.setAccent (ui::ampColour);
    perfPanel.setAccent   (ui::perfColour);

    // リサイズ不要なら次の2行は削除して、setSize だけにしてください
    setResizable (true, true);
    setResizeLimits (880, 640, 1500, 1000);   // ヘッダーに入りきる最小幅

    setSize (900, 720);
}

AnalogyAudioProcessorEditor::~AnalogyAudioProcessorEditor()
{
    setLookAndFeel (nullptr);   // 外し忘れると終了時にクラッシュする
}

void AnalogyAudioProcessorEditor::paint (juce::Graphics& g)
{
    // 木枠（ウォールナット）のイメージ：ベタ塗り
    g.fillAll (ui::windowBackground);

    auto header = getLocalBounds().reduced (10).removeFromTop (34);
    g.setColour (ui::textPrimary);
    g.setFont (20.0f);
    g.drawText ("Analogy", header.withTrimmedLeft (4), juce::Justification::centredLeft);
}

void AnalogyAudioProcessorEditor::resized()
{
    constexpr int gap = 8;

    auto area = getLocalBounds().reduced (10);

    // ヘッダー：左にタイトル（paint で描画）、右に Master と Bend のスライダー
    auto header = area.removeFromTop (34);
    bendSlider.setBounds   (header.removeFromRight (190).reduced (0, 5));
    header.removeFromRight (12);
    masterSlider.setBounds (header.removeFromRight (230).reduced (0, 5));
    header.removeFromRight (16);
    presetBar.setBounds    (header.removeFromRight (300).reduced (0, 5));

    keyboardComponent.setBounds (area.removeFromBottom (100));
    area.removeFromBottom (gap);

    // 残りの高さを3段に配分する
    const int usable = area.getHeight() - gap * 2;
    auto row1 = area.removeFromTop (juce::roundToInt (usable * 0.35f));   // OSC
    area.removeFromTop (gap);
    auto row2 = area.removeFromTop (juce::roundToInt (usable * 0.36f));   // Filter | LFO
    area.removeFromTop (gap);
    auto row3 = area;                                                     // Volume Env | Glide/Boost

    // 左右に分ける小さな道具（左の割合を指定）
    auto split = [gap] (juce::Rectangle<int> r, float leftRatio)
    {
        auto left = r.removeFromLeft (juce::roundToInt (r.getWidth() * leftRatio));
        r.removeFromLeft (gap);
        return std::pair<juce::Rectangle<int>, juce::Rectangle<int>> { left, r };
    };

    auto [o1, o2] = split (row1, 0.5f);
    osc1Panel.setBounds (o1);
    osc2Panel.setBounds (o2);

    // 2段目と3段目は同じ比率で割って、境界線を縦に揃える
    auto [filterArea, lfoArea] = split (row2, 0.58f);
    filterPanel.setBounds (filterArea);
    lfoPanel.setBounds (lfoArea);

    auto [ampArea, perfArea] = split (row3, 0.58f);
    ampEnvPanel.setBounds (ampArea);
    perfPanel.setBounds (perfArea);
}