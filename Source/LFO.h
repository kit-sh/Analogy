#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#ifndef ANALOGY_LFO_H
#define ANALOGY_LFO_H

#endif //ANALOGY_LFO_H

class LFO {
public:
    enum class Shape { Sine, Triangle, Saw, Square};

    void prepare(double newSampleRate) {
        sampleRate = newSampleRate;
        setSmoothingMs (3.0f);
        smoothed = 0.0f;
    }

    void setSmoothingMs (float ms)
    {
        smoothCoef = 1.0f - std::exp (-1.0f / (0.001f * ms * static_cast<float>(sampleRate)));
    }

    void setRate(float hz) {delta = static_cast<double>(hz) / sampleRate;}
    void setShape(Shape s) {shape = s;}
    void resetPhase() {phase = 0.0;}

    float getNextSample() {
        float out = 0.0f;

        switch (shape) {
            case Shape::Sine:
                out = std::sin(juce::MathConstants<float>::twoPi * static_cast<float>(phase));
                break;
            case Shape::Triangle:
                out = 1.0f - 4.0f * std::abs(static_cast<float>(phase) - 0.5f);
                break;
            case Shape::Saw:
                out = 2.0f * static_cast<float>(phase) - 1.0f;
                break;
            case Shape::Square:
                out = phase < 0.5 ? 1.0f: -1.0f;
                break;
        }

        phase += delta;
        if (phase >= 1.0) {
            phase -= 1.0;
        }

        const bool needsSmoothing = (shape == Shape::Square
                          || shape == Shape::Saw);
        if (needsSmoothing)
            smoothed += (out - smoothed) * smoothCoef;
        else
            smoothed = out;
        return smoothed;
    }



private:
    double sampleRate = 44100;
    float smoothed = 0.0f;
    float smoothCoef = 0.1f;
    double phase = 0.0;
    double delta = 0.0;
    Shape shape = Shape::Sine;
    juce::Random random;
};