#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>

#ifndef ANALOGY_UIPARTS_H
#define ANALOGY_UIPARTS_H

#endif //ANALOGY_UIPARTS_H


using Apvts = juce::AudioProcessorValueTreeState;

// 色は全部ここに集める（変えたいときはここだけ直す）
namespace ui
{
    // 木枠
    inline const juce::Colour windowBackground { 0xff471014 };

    // 黒いパネル
    inline const juce::Colour panelBackground  { 0xff1d1c1a };
    inline const juce::Colour panelInset       { 0xff12110f };   // ComboBox などの凹んだ部分
    inline const juce::Colour panelOutline     { 0xff3b3832 };
    inline const juce::Colour knobTrack        { 0xff3a362f };
    inline const juce::Colour knobBody         { 0xff45423d };   // つまみ本体（ベタ塗り）

    // 文字（クリーム色）
    inline const juce::Colour textPrimary      { 0xffeadfc4 };
    inline const juce::Colour textSecondary    { 0xffa89f8a };

    // セクションごとのアクセント色
    inline const juce::Colour accent           { 0xffe8782a };   // 既定（オレンジ）
    inline const juce::Colour oscColour        { 0xffe8782a };   // オレンジ
    inline const juce::Colour filterColour     { 0xffe3b23c };   // マスタード
    inline const juce::Colour lfoColour        { 0xff3fa7a0 };   // ティール
    inline const juce::Colour ampColour        { 0xffd4533d };   // れんが色
    inline const juce::Colour perfColour       { 0xff5b9bd5 };   // 淡いブルー
}

// 部品の中にあるつまみ・チェックボックス・ComboBox に、アクセント色を再帰的に設定する
inline void applyAccent (juce::Component& c, juce::Colour accent)
{
    if (auto* s = dynamic_cast<juce::Slider*> (&c))
    {
        s->setColour (juce::Slider::rotarySliderFillColourId, accent);
        s->setColour (juce::Slider::trackColourId,            accent);
    }
    else if (auto* t = dynamic_cast<juce::ToggleButton*> (&c))
    {
        t->setColour (juce::ToggleButton::tickColourId, accent);
    }
    else if (auto* b = dynamic_cast<juce::ComboBox*> (&c))
    {
        b->setColour (juce::ComboBox::arrowColourId, accent);
    }

    for (auto* child : c.getChildren())
        applyAccent (*child, accent);
}

//==============================================================================
// セクションの枠。背景・枠線・タイトルを描く。子の置き場所は content() で取る。
class Panel : public juce::Component
{
public:
    explicit Panel (const juce::String& title) : panelTitle (title) {}

    // セクションの色（タイトル・枠線・つまみの色が変わる）。
    // パネルの中身を作り終えてから呼ぶこと（エディターのコンストラクターで呼ぶ）
    void setAccent (juce::Colour c)
    {
        accentColour = c;
        applyAccent (*this, c);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);

        g.setColour (ui::panelBackground);
        g.fillRoundedRectangle (r, 6.0f);

        g.setColour (accentColour.withAlpha (0.35f));   // 枠線はアクセント色を薄くしたもの
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        g.setColour (accentColour);
        g.setFont (14.0f);
        g.drawText (panelTitle, 12, 4, getWidth() - 24, 20, juce::Justification::centredLeft);
    }

protected:
    // タイトルの下の、部品を置いてよい領域
    juce::Rectangle<int> content() const
    {
        auto r = getLocalBounds().reduced (8);
        r.removeFromTop (22);
        return r;
    }

private:
    juce::String panelTitle;
    juce::Colour accentColour { ui::accent };
};

//==============================================================================
// ラベル + つまみ + 値表示 + APVTSとの接続を1つにまとめた部品
class LabeledSlider : public juce::Component
{
public:
    LabeledSlider (Apvts& apvts, const juce::String& paramID, const juce::String& text)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
        addAndMakeVisible (slider);

        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);

        // 範囲・初期値・スキューはパラメーター側の設定が使われる
        attachment = std::make_unique<Apvts::SliderAttachment> (apvts, paramID, slider);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (16));
        slider.setBounds (r);
    }

private:
    juce::Slider slider;
    juce::Label  label;

    // 必ず最後に宣言する（スライダーより先に破棄されるように）
    std::unique_ptr<Apvts::SliderAttachment> attachment;
};

//==============================================================================
// LabeledSlider を等間隔で横に並べるだけの部品
class KnobRow : public juce::Component
{
public:
    void add (Apvts& apvts, const juce::String& paramID, const juce::String& text)
    {
        auto s = std::make_unique<LabeledSlider> (apvts, paramID, text);
        addAndMakeVisible (*s);
        items.push_back (std::move (s));
    }

    void resized() override
    {
        if (items.empty())
            return;

        auto r = getLocalBounds();
        const int w = r.getWidth() / (int) items.size();

        for (auto& s : items)
            s->setBounds (r.removeFromLeft (w));
    }

private:
    std::vector<std::unique_ptr<LabeledSlider>> items;
};

//==============================================================================
// ヘッダー用の細い横スライダー（左にラベル、右に値）。高さ24px程度で使う
class InlineSlider : public juce::Component
{
public:
    InlineSlider (Apvts& apvts, const juce::String& paramID, const juce::String& text,
                  int labelWidth = 86)
        : labelW (labelWidth)
    {
        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        addAndMakeVisible (slider);

        attachment = std::make_unique<Apvts::SliderAttachment> (apvts, paramID, slider);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromLeft (labelW));
        slider.setBounds (r);
    }

private:
    int labelW;
    juce::Label  label;
    juce::Slider slider;

    // 必ず最後に宣言する
    std::unique_ptr<Apvts::SliderAttachment> attachment;
};