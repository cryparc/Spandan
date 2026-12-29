/*
  ==============================================================================

    Oscillator.h
    Created: August 2026
    Author:  prash

    Description: A simple Oscillator (Sine, Saw, Square, Triangle) implementation.
  ==============================================================================
*/

#pragma once

#include <cmath>
#include <cstdint>
#include <numbers>
#include <algorithm>
#include "ModularCore.h"
#include <array>

namespace spandan
{
  /**
   *
   * @brief Numerically Controlled Oscillator(NCO) conforming to spandan::DspModule.
   *
   * Supports Sine, Saw, Square / Pulse(with PWM), Triangle, and Deterministic Uniform Noise.
   * Features decoupled Phase Modulation(PM) to preserve base accumulator frequency stability.
   *
   */

  class Oscillator : public DspModule
  {
  public:
    enum class WaveformType : uint8_t
    {
      Sine = 0,
      Saw,
      Square,
      Triangle,
      Noise
    };

    Oscillator() = default;
    ~Oscillator() = default;

    void prepare(double sampleRate) noexcept override;
    void reset() noexcept override;

    /**
     *
     * @brief Evaluates one sample from the oscillator
     * @param phaseModulation Instantaneous phase modulation input (EXAMPLE- from an Audio rate modulaator or FM)
     * @param moudlationOffset Array of of smoothed modulation offsets indexed by spandan::ParameterID
     * @return Bipolar audio sample in the range [-1.0, 1.0]
     *
     */

    float processSample(float phaseModulation, const float *modulationOffsets) noexcept override;

    void setBaseFrequency(float freqHz) noexcept;
    void setWaveform(WaveformType type) noexcept;
    void setPulseWidth(float width) noexcept;

    [[nodiscard]] float getBaseFrequency() const noexcept { return baseFrequency; }
    [[nodiscard]] WaveformType getWaveform() const noexcept { return waveform; }
    [[nodiscard]] float getPhase() const noexcept { return currentPhase; }

    static constexpr size_t MAX_UNISON_VOICES = 8;

    void setOctave(int octaveOffset) noexcept;
    void setSemitone(int semitoneOffset) noexcept;
    void setFineTune(float centsOffset) noexcept;
    void setUnisonVoices(int voices) noexcept;
    void setUnisonDetune(float detune) noexcept;
    void setUnisonBlend(float blend) noexcept;

  private:
    double currentSampleRate{44100.0};
    float baseFrequency{440.0f};
    float currentPhase{0.0f};
    float pulseWidth{0.5f};
    WaveformType waveform{WaveformType::Saw};

    uint32_t lcgstate{0x12345678}; // Linear Congruential Generator state for noise generation

    [[nodiscard]] static float wrapPhase(float phase) noexcept
    {
      phase -= std::floor(phase);
      return (phase >= 1.0f) ? 0.0f : phase;
    }

    [[nodiscard]] float generateNoiseSample() noexcept
    {
      // 32 bit LINEAR CONGRUENTIAL generator (Numerical Recipes)
      lcgstate = (lcgstate * 1664525u + 1013904223u);
      return static_cast<float>(lcgstate) * (2.0f / 4294967295.0f) - 1.0f; // Scale to [-1.0, 1.0]
    }

    int octave{0};
    int semitone{0};
    float fineTuneCents{0.0f};
    int unisonVoices{1};
    float unisonDetune{0.0f};
    float unisonBlend{1.0f};

    std::array<float, MAX_UNISON_VOICES> unisonPhases{};
  };
}
