/*
  ==============================================================================

    Oscillator.cpp
    Created: August 2026
    Author:  prash

    Description: A simple Oscillator (Sine, Saw, Square, Triangle) implementation.
  ==============================================================================
*/

#include "Oscillator.h"

namespace spandan
{

    void Oscillator::prepare(double sampleRate) noexcept
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        reset();
    }

    void Oscillator::reset() noexcept
    {
        currentPhase = 0.0f;
        lcgstate = 0x12345678;
    }

    void Oscillator::setBaseFrequency(float freqHz) noexcept
    {
        baseFrequency = std::clamp(freqHz, 0.001f, 20000.0f);
    }

    void Oscillator::setWaveform(WaveformType type) noexcept
    {
        waveform = type;
    }

    void Oscillator::setPulseWidth(float width) noexcept
    {
        pulseWidth = std::clamp(width, 0.01f, 0.99f);
    }

    float Oscillator::processSample(float phaseModulation, const float *modulationOffsets) noexcept
    {
        float totalPitchOffsetSemitones = 0.0f;
        float totalFineTuneCents = 0.0f;
        float effectivePulseWidth = pulseWidth;
        WaveformType activeWaveform = waveform;

        if (modulationOffsets != nullptr)
        {
            totalPitchOffsetSemitones += modulationOffsets[static_cast<size_t>(ParameterID::Pitch)];
            totalFineTuneCents += modulationOffsets[static_cast<size_t>(ParameterID::FineTune)];

            effectivePulseWidth += modulationOffsets[static_cast<size_t>(ParameterID::PulseWidth)];
            effectivePulseWidth = std::clamp(effectivePulseWidth, 0.01f, 0.99f);

            const float waveOffset = modulationOffsets[static_cast<size_t>(ParameterID::Waveform)];

            if (std::abs(waveOffset) >= 0.5f)
            {
                const auto targetType = static_cast<int>(waveform) + static_cast<int>(std::round(waveOffset));
                activeWaveform = static_cast<WaveformType>(std::clamp(targetType, 0, 4));
            }
        }

        const float totalCents = totalFineTuneCents + (totalPitchOffsetSemitones * 100.0f);
        const float detunedFreq = baseFrequency * std::exp2(totalCents * (1.0f / 1200.0f));
        const float clampedFreq = std::clamp(detunedFreq, 0.0f, static_cast<float>(currentSampleRate * 0.5f));

        const float phaseIncrement = clampedFreq / static_cast<float>(currentSampleRate);

        const float readPhase = wrapPhase(currentPhase + phaseModulation);

        const float warpedPhase = (readPhase < effectivePulseWidth)
                                      ? 0.5f * (readPhase / effectivePulseWidth)
                                      : 0.5f + 0.5f * ((readPhase - effectivePulseWidth) / (1.0f - effectivePulseWidth));

        float outputSample = 0.0f;

        switch (activeWaveform)
        {
        case WaveformType::Sine:
        {
            outputSample = std::sin(readPhase * (2.0f * 3.14159265358979323846f));
            break;
        }

        case WaveformType::Saw:
        {
            outputSample = (2.0f * readPhase) - 1.0f;
            break;
        }

        case WaveformType::Square:
        {
            outputSample = (readPhase < effectivePulseWidth) ? 1.0f : -1.0f;
            break;
        }

        case WaveformType::Triangle:
        {
            outputSample = (2.0f * std::abs((2.0f * readPhase) - 1.0f)) - 1.0f;
            break;
        }

        case WaveformType::Noise:
        {
            outputSample = generateNoiseSample();
            break;
        }

        default:
            outputSample = 0.0f;
            break;
        }

        currentPhase = wrapPhase(currentPhase + phaseIncrement);

        return outputSample;
    }
}
