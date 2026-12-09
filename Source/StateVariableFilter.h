/*
  ==============================================================================

    StateVariableFilter.h
    Created: 29 Sep 2026 10:22:45pm
    Author:  prash

    Description: A simple state variable filter implementation supporting low-pass, high-pass, and band-pass filtering.
  ==============================================================================
*/

#pragma once
#include <cmath>
#include <algorithm>
#include "ModularCore.h"

namespace spandan
{

  /**
   *
   * @brief Zero-Delay Feedback (ZDF) Topology-Preserving Transform (TPT) State Variable Filter implementation.
   * Conforms to spandan::DspModule.
   *
   */

  class StateVariableFilter : public DspModule
  {
  public:
    enum class FilterMode : uint8_t
    {
      LowPass = 0,
      HighPass,
      BandPass,
      Notch
    };

    StateVariableFilter() noexcept = default;
    ~StateVariableFilter() noexcept = default;

    void prepare(double sampleRate) noexcept override
    {
      currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
      reset();
    }

    void reset() noexcept override
    {
      s1 = 0.0f;
      s2 = 0.0f;
    }

    void setCutoff(float cutoffHz) noexcept
    {
      baseCutoff = cutoffHz;
    }

    void setMode(FilterMode mode) noexcept
    {
      filterMode = mode;
    }

    void setResonance(float resonance) noexcept
    {
      resonanceQ = std::clamp(resonance, 0.1f, 20.0f);
    }

    [[nodiscard]] float getCutoff() const noexcept { return baseCutoff; }
    [[nodiscard]] FilterMode getMode() const noexcept { return filterMode; }
    [[nodiscard]] float getResonance() const noexcept { return resonanceQ; }

    float processSample(float input, const float *modulationOffsets) noexcept override
    {
      float effectiveCutoff = baseCutoff;
      float effectiveResonance = resonanceQ;
      FilterMode activeMode = filterMode;

      if (modulationOffsets != nullptr)
      {
        const float cutoffModSemitones = modulationOffsets[static_cast<size_t>(ParameterID::Cutoff)];

        if (std::abs(cutoffModSemitones) > 0.0001f)
        {
          effectiveCutoff *= std::exp2(cutoffModSemitones * (1.0f / 12.0f));
        }

        effectiveResonance += modulationOffsets[static_cast<size_t>(ParameterID::Resonance)];

        const float modeOffset = modulationOffsets[static_cast<size_t>(ParameterID::FilterType)];

        if (std::abs(modeOffset) >= 0.5f)
        {
          const auto target = static_cast<int>(filterMode) + static_cast<int>(std::round(modeOffset));
          activeMode = static_cast<FilterMode>(std::clamp(target, 0, 3));
        }
      }

      // This clamp provides a safety against Nyquist frequency explosions and ensures stability of the filter.
      const float maxCutoff = static_cast<float>(currentSampleRate * 0.49);
      effectiveCutoff = std::clamp(effectiveCutoff, 20.0f, maxCutoff);
      effectiveResonance = std::clamp(effectiveResonance, 0.1f, 20.0f);

      // This is Topology-Preserving Transform (TPT) implementation of the State Variable Filter.
      // g=tan(pi*fc/fs)
      constexpr float pi = 3.14159265358979323846f;
      const float g = std::tan(pi * effectiveCutoff / static_cast<float>(currentSampleRate));
      const float k = 1.0f / effectiveResonance;
      const float a0 = 1.0f / (1.0f + g * (g + k));

      // Difference equations for the state variable filter
      const float hp = a0 * (input - (g + k) * s1 - s2);
      const float bp = g * hp + s1;

      s1 = g * hp + bp;

      const float lp = g * bp + s2;

      s2 = g * bp + lp;

      // Trapping Denormals | NaNs
      if (std::isnan(s1) || std::isinf(s1))
        s1 = 0.0f;
      if (std::isnan(s2) || std::isinf(s2))
        s2 = 0.0f;

      switch (activeMode)
      {
      case FilterMode::LowPass:
        return lp;

      case FilterMode::HighPass:
        return hp;

      case FilterMode::BandPass:
        return bp;

      case FilterMode::Notch:
        return hp + lp;

      default:
        return lp;
      }
    }

  private:
    double currentSampleRate{44100.0};
    float baseCutoff{1000.0f};

    // Buterworth Filter default Q = 3dB Point
    float resonanceQ{0.707f};

    FilterMode filterMode{FilterMode::LowPass};

    float s1{0.0f};
    float s2{0.0f};
  };
}
