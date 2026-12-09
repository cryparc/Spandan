/*
  ==============================================================================

    ADSR.h
    Created: Sep 2026
    Author:  prash

    Description: A simple ADSR (Attack, Decay, Sustain, Release) envelope generator implementation.
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <cmath>
#include "ModularCore.h"

namespace spandan
{
  /**
   *
   * @brief Analog-Modeled RC ADSR Envelope Generator
   * Conforms to spandan::DspModule.
   *
   */

  class ADSR : public DspModule
  {
  public:
    ADSR() noexcept = default;
    ~ADSR() noexcept = default;

    enum class State : uint8_t
    {
      Idle = 0,
      Attack,
      Decay,
      Sustain,
      Release
    };

    struct Parameters
    {
      float attackTimeSeconds{0.01f};
      float decayTimeSeconds{0.10f};
      float sustainLevel{0.80f};
      float releaseTimeSeconds{0.20f};
    };

    void prepare(double sampleRate) noexcept override;
    void reset() noexcept override;

    void setParameters(const Parameters &params) noexcept;

    void noteOn() noexcept;
    void noteOff() noexcept;
    void setSampleRate(double sampleRate) noexcept { prepare(sampleRate); }
    void setAttackTime(float attackSeconds) noexcept;
    void setDecayTime(float decaySeconds) noexcept;
    void setSustainLevel(float sustain) noexcept;
    void setReleaseTime(float releaseSeconds) noexcept;
    void gate(bool isPressed) noexcept { isPressed ? noteOn() : noteOff(); }
    [[nodiscard]] float process() noexcept { return processSample(0.0f, nullptr); }

    [[nodiscard]] bool isActive() const noexcept { return currentState != State::Idle; }
    [[nodiscard]] State getState() const noexcept { return currentState; }
    [[nodiscard]] float getOutput() const noexcept { return outputLevel; }

    /**
     * @brief Evaluates one sample of the envelope.
     * @param input Ignored for envelope generation (or can act as gate input).
     * @param modulationOffsets Array of smoothed modulation offsets.
     * @return Normalized unipolar envelope level in [0.0, 1.0].
     */

    float processSample(float input, const float *modulationOffsets) noexcept override;

  private:
    void calculateCoefficients() noexcept;
    double currentSampleRate{44100.0};

    Parameters params;
    State currentState{State::Idle};

    float outputLevel{0.0f}; // Recursive IIR RC filter coefficients
    float attackCoef{0.0f};
    float attackBase{0.0f};
    float decayCoef{0.0f};
    float decayBase{0.0f};
    float releaseCoef{0.0f};
    float releaseBase{0.0f};

    static constexpr float targetRatioA{0.3f};     // 30% target overshoot for attack
    static constexpr float targetRatioDR{0.0001f}; // Asymptotic target for decay/release
  };
}
