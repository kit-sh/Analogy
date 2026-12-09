#pragma once
#include "UiParts.h"

#ifndef ANALOGY_SYNTHLOOKANDFEEL_H
#define ANALOGY_SYNTHLOOKANDFEEL_H

#endif //ANALOGY_SYNTHLOOKANDFEEL_H



class SynthLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SynthLookAndFeel()
    {
        using namespace ui;

        setColour (juce::ResizableWindow::backgroundColourId, windowBackground);

        // つまみ（アクセント色は、各パネルの setAccent で上書きされる）
        setColour (juce::Slider::rotarySliderFillColourId,    accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, knobTrack);
        setColour (juce::Slider::thumbColourId,               textPrimary);   // 白ではなくクリーム色

        // 横スライダー（ヘッダー用）
        setColour (juce::Slider::trackColourId,      accent);
        setColour (juce::Slider::backgroundColourId, knobTrack);

        // 値の表示ボックス（枠と背景を消して目立たなくする）
        setColour (juce::Slider::textBoxTextColourId,       textPrimary);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,  accent.withAlpha (0.4f));

        // ラベル
        setColour (juce::Label::textColourId, textSecondary);

        // ComboBox（黒く凹んだ見た目）
        setColour (juce::ComboBox::backgroundColourId, panelInset);
        setColour (juce::ComboBox::outlineColourId,    panelOutline);
        setColour (juce::ComboBox::textColourId,       textPrimary);
        setColour (juce::ComboBox::arrowColourId,      accent);

        // ComboBoxを開いたときのメニュー
        setColour (juce::PopupMenu::backgroundColourId,            panelBackground);
        setColour (juce::PopupMenu::textColourId,                  textPrimary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId,       textPrimary);

        // チェックボックス
        setColour (juce::ToggleButton::textColourId,         textPrimary);
        setColour (juce::ToggleButton::tickColourId,         accent);
        setColour (juce::ToggleButton::tickDisabledColourId, textSecondary);

        // ボタン（Save / Delete）
        setColour (juce::TextButton::buttonColourId,   panelInset);
        setColour (juce::TextButton::buttonOnColourId, accent);
        setColour (juce::TextButton::textColourOffId,  textPrimary);
        setColour (juce::TextButton::textColourOnId,   panelInset);

        // 鍵盤（象牙色の白鍵、茶がかった黒鍵、押したときはオレンジ）
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId,          juce::Colour (0xfff1e8d0));
        setColour (juce::MidiKeyboardComponent::blackNoteColourId,          juce::Colour (0xff1a1410));
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId,   juce::Colour (0xff6b5a44));
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha (0.25f));
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId,      accent.withAlpha (0.65f));
        setColour (juce::MidiKeyboardComponent::textLabelColourId,           juce::Colour (0xff6b5a44));
        setColour (juce::MidiKeyboardComponent::shadowColourId,              juce::Colours::transparentBlack);
    }

    // Moog 風のつまみ：黒い本体、アクセント色の縁、クリーム色の指示線、周囲の目盛り
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (2.0f);
        const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
        if (size <= 0.0f)
            return;

        const auto centre  = bounds.getCentre();
        const float outerR = size * 0.5f;
        const auto accent  = slider.findColour (juce::Slider::rotarySliderFillColourId);
        const float angle  = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // --- 目盛り：現在の値までをアクセント色で点灯させる ---
        constexpr int numTicks = 11;
        const float tickOuter = outerR;
        const float tickInner = outerR * 0.84f;

        for (int i = 0; i < numTicks; ++i)
        {
            const float t = (float) i / (float) (numTicks - 1);
            const float a = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const bool lit = sliderPos > 0.001f && t <= sliderPos + 0.001f;

            g.setColour (lit ? accent : ui::textSecondary.withAlpha (0.35f));
            g.drawLine (juce::Line<float> (centre.getPointOnCircumference (tickInner, a),
                                           centre.getPointOnCircumference (tickOuter, a)),
                        1.6f);
        }

        // --- つまみ本体 ---
        const float knobR = outerR * 0.70f;
        auto knob = juce::Rectangle<float> (knobR * 2.0f, knobR * 2.0f).withCentre (centre);

        // 本体（ベタ塗り）
        g.setColour (ui::knobBody);
        g.fillEllipse (knob);

        // アクセント色の縁
        g.setColour (accent.withAlpha (0.9f));
        g.drawEllipse (knob.reduced (1.0f), 2.0f);

        // --- 指示線（クリーム色） ---
        const float pw = juce::jmax (2.0f, knobR * 0.13f);
        juce::Path pointer;
        pointer.addRoundedRectangle (-pw * 0.5f, -knobR + 3.0f, pw, knobR * 0.55f, pw * 0.5f);

        g.setColour (ui::textPrimary);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    }
};