#ifndef ANALOG_WAVEFORMVIEW_H
#define ANALOG_WAVEFORMVIEW_H

#endif //ANALOG_WAVEFORMVIEW_H

#pragma once
#include "UiParts.h"
#include "Constants.h"        // numOscs, waveTableSize
#include "PluginProcessor.h"

// モデルが生成した1周期分の波形（2048点）を表示する小さな部品。
// プロセッサーに渡されたコピーを、20Hzで読んで描く（オーディオスレッドのデータは直接読まない）
class WaveformView : public juce::Component, private juce::Timer
{
public:
    WaveformView (AnalogyAudioProcessor& p, int oscIndex)
        : processor (p), index (oscIndex)
    {
        startTimerHz (20);
    }

    ~WaveformView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();

        g.setColour (ui::panelInset);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (ui::panelOutline);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);

        const float midY = r.getCentreY();
        g.setColour (ui::panelOutline);
        g.drawHorizontalLine ((int) midY, r.getX(), r.getRight());

        // 形を見せたいので、振幅は表示の高さに合わせて正規化する
        float peak = 0.0f;
        for (float v : wave)
            peak = juce::jmax (peak, std::abs (v));

        if (peak < 1.0e-4f)
            return;   // まだ波形がない（鍵盤を一度も押していない）

        const float amp = (r.getHeight() * 0.5f - 3.0f) / peak;
        const int   w   = juce::jmax (2, (int) r.getWidth());

        juce::Path path;
        for (int x = 0; x < w; ++x)
        {
            const float v  = wave[(size_t) (x * (waveTableSize - 1) / (w - 1))];
            const float px = r.getX() + (float) x;
            const float py = midY - v * amp;

            if (x == 0) path.startNewSubPath (px, py);
            else        path.lineTo (px, py);
        }

        g.setColour (ui::oscColour);
        g.strokePath (path, juce::PathStrokeType (1.5f));
    }

private:
    void timerCallback() override
    {
        std::array<float, waveTableSize> next;
        processor.copyWave (index, next);

        if (next != wave)      // 変わったときだけ再描画する
        {
            wave = next;
            repaint();
        }
    }

    AnalogyAudioProcessor& processor;
    int index;
    std::array<float, waveTableSize> wave {};
};