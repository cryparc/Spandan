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
        unisonPhases.fill(0.0f);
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
        float totalPitchOffsetSemitones = static_cast<float>((octave * 12) + semitone);
        float totalFineTuneCents = fineTuneCents;
        float effectivePulseWidth = pulseWidth;
        WaveformType activeWaveform = waveform;
        float effectiveDetune = unisonDetune;
        float effectiveBlend = unisonBlend;
        int effectiveVoices = unisonVoices;

        if (modulationOffsets != nullptr)
        {
            totalPitchOffsetSemitones += modulationOffsets[static_cast<size_t>(ParameterID::Pitch)];
            totalFineTuneCents += modulationOffsets[static_cast<size_t>(ParameterID::FineTune)];
            totalPitchOffsetSemitones += modulationOffsets[static_cast<size_t>(ParameterID::Octave)] * 12.0f;
            totalPitchOffsetSemitones += modulationOffsets[static_cast<size_t>(ParameterID::Semitone)];

            effectivePulseWidth += modulationOffsets[static_cast<size_t>(ParameterID::PulseWidth)];
            effectivePulseWidth = std::clamp(effectivePulseWidth, 0.01f, 0.99f);

            effectiveDetune = std::clamp(effectiveDetune + modulationOffsets[static_cast<size_t>(ParameterID::UnisonDetune)],
                                         0.0f, 1.0f);
            effectiveBlend = std::clamp(
                effectiveBlend + modulationOffsets[static_cast<size_t>(ParameterID::UnisonBlend)],
                0.0f, 1.0f);

            const float waveOffset = modulationOffsets[static_cast<size_t>(ParameterID::Waveform)];

            if (std::abs(waveOffset) >= 0.5f)
            {
                const auto targetType = static_cast<int>(waveform) + static_cast<int>(std::round(waveOffset));
                activeWaveform = static_cast<WaveformType>(std::clamp(targetType, 0, 4));
            }
        }

        const float totalCents = totalFineTuneCents + (totalPitchOffsetSemitones * 100.0f);
        const float detunedFreq = baseFrequency * std::exp2(totalCents * (1.0f / 1200.0f));
        const float nyquist = static_cast<float>(currentSampleRate * 0.5f);

        const auto evaluateWaveSample = [](WaveformType wave,
                                           float phase,
                                           float width,
                                           float noiseSample) noexcept
        {
            const float warpedPhase = (phase < width)
                                          ? 0.5f * (phase / width)
                                          : 0.5f + 0.5f * ((phase - width) / (1.0f - width));

            switch (wave)
            {
            case WaveformType::Sine:
                return std::sin(warpedPhase * (2.0f * 3.14159265358979323846f));
            case WaveformType::Saw:
                return (2.0f * warpedPhase) - 1.0f;
            case WaveformType::Square:
                return (phase < width) ? 1.0f : -1.0f;
            case WaveformType::Triangle:
                return (2.0f * std::abs((2.0f * warpedPhase) - 1.0f)) - 1.0f;
            case WaveformType::Noise:
                return noiseSample;
            default:
                return 0.0f;
            }
        };

        lcgstate = (lcgstate * 1664525u) + 1013904223u;
        const float noiseSample = (static_cast<float>(lcgstate >> 8) / 16777216.0f) * 2.0f - 1.0f;

        if (effectiveVoices <= 1 || activeWaveform == WaveformType::Noise)
        {
            const float clampedFreq = std::clamp(detunedFreq, 0.0f, nyquist);
            const float phaseIncrement = clampedFreq / static_cast<float>(currentSampleRate);
            const float readPhase = wrapPhase(unisonPhases[0] + phaseModulation);

            const float out = evaluateWaveSample(activeWaveform,
                                                 readPhase,
                                                 effectivePulseWidth,
                                                 noiseSample);
            unisonPhases[0] = wrapPhase(unisonPhases[0] + phaseIncrement);
            currentPhase = unisonPhases[0];
            return out;
        }

        constexpr float MAX_UNISON_SPREAD_CENTS = 50.0f; // +/- 50 cents at detune == 1.0
        float sampleSum = 0.0f;
        float weightSum = 0.0f;

        for (int i = 0; i < effectiveVoices; ++i)
        { // Symmetric spread in [-1.0, +1.0]
            const float normPos = (2.0f * static_cast<float>(i) / static_cast<float>(effectiveVoices - 1)) - 1.0f;
            const float voiceCents = normPos * effectiveDetune * MAX_UNISON_SPREAD_CENTS;
            const float voiceFreq = std::clamp(
                detunedFreq * std::exp2(voiceCents * (1.0f / 1200.0f)),
                0.0f, nyquist);

            const float voiceInc = voiceFreq / static_cast<float>(currentSampleRate);
            const float readPhase = wrapPhase(unisonPhases[static_cast<size_t>(i)] + phaseModulation);
            const float voiceSample = evaluateWaveSample(activeWaveform, readPhase, effectivePulseWidth, 0.0f);

            const bool isCenterVoice = (effectiveVoices % 2 == 1)
                                           ? (i == effectiveVoices / 2)
                                           : (i == (effectiveVoices / 2) - 1 || i == (effectiveVoices / 2));

            const float weight = isCenterVoice ? 1.0f : effectiveBlend;
            sampleSum += voiceSample * weight;
            weightSum += weight;

            unisonPhases[static_cast<size_t>(i)] = wrapPhase(unisonPhases[static_cast<size_t>(i)] + voiceInc);
        }

        currentPhase = unisonPhases[0];
        return (weightSum > 0.0f) ? (sampleSum / weightSum) : 0.0f;
    }

    void Oscillator::setOctave(int octaveOffset) noexcept
    {
        octave = std::clamp(octaveOffset, -4, 4);
    }

    void Oscillator::setSemitone(int semitoneOffset) noexcept
    {
        semitone = std::clamp(semitoneOffset, -12, 12);
    }

    void Oscillator::setFineTune(float centsOffset) noexcept
    {
        fineTuneCents = std::clamp(centsOffset, -100.0f, 100.0f);
    }

    void Oscillator::setUnisonVoices(int voices) noexcept
    {
        unisonVoices = std::clamp(voices, 1, static_cast<int>(MAX_UNISON_VOICES));
    }

    void Oscillator::setUnisonDetune(float detune) noexcept
    {
        unisonDetune = std::clamp(detune, 0.0f, 1.0f);
    }

    void Oscillator::setUnisonBlend(float blend) noexcept
    {
        unisonBlend = std::clamp(blend, 0.0f, 1.0f);
    }
}
