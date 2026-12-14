#include "TestHarness.h"
#include "StateVariableFilter.h"
#include "ModularCore.h"

#include <algorithm>
#include <array>
#include <cmath>

void runFilterTests()
{
    constexpr double sampleRate = 44100.0;
    constexpr float twoPi = 6.28318530718f;
    std::array<float, static_cast<size_t>(spandan::ParameterID::Count)> mods{};

    // 1. Numerical Stability (Dirac delta, high-amplitude noise, Nyquist step)
    {
        spandan::StateVariableFilter svf;
        svf.prepare(sampleRate);
        svf.setMode(spandan::StateVariableFilter::FilterMode::LowPass);
        svf.setResonance(10.0f);

        uint32_t rng = 0x9E3779B9u;
        for (int i = 0; i < 10000; ++i)
        {
            rng = rng * 1664525u + 1013904223u;
            const float noise = (static_cast<float>(rng) / 2147483648.0f - 1.0f) * 4.0f;
            const float input = (i == 0) ? 1.0f : ((i % 2 == 0) ? 1.0f : -1.0f) * 0.5f + noise;

            svf.setCutoff(20.0f + 19980.0f * (static_cast<float>(i % 100) / 100.0f));
            const float out = svf.processSample(input, mods.data());
            SPANDAN_ASSERT(!std::isnan(out) && !std::isinf(out));
        }
    }

    // 2. Passband (100 Hz < 0.5 dB loss) & Stopband (10 kHz > 30 dB attenuation) at 1000 Hz cutoff
    {
        spandan::StateVariableFilter svf;
        svf.prepare(sampleRate);
        svf.setMode(spandan::StateVariableFilter::FilterMode::LowPass);
        svf.setCutoff(1000.0f);
        svf.setResonance(0.7071f);

        float maxPass = 0.0f;
        for (int i = 0; i < 4410; ++i)
        {
            const float x = std::sin(twoPi * 100.0f * (static_cast<float>(i) / static_cast<float>(sampleRate)));
            const float y = svf.processSample(x, mods.data());
            if (i > 1000)
                maxPass = std::max(maxPass, std::abs(y));
        }
        const float passLossDb = -20.0f * std::log10(maxPass);
        SPANDAN_ASSERT(passLossDb < 0.5f);

        svf.reset();
        float maxStop = 0.0f;
        for (int i = 0; i < 4410; ++i)
        {
            const float x = std::sin(twoPi * 10000.0f * (static_cast<float>(i) / static_cast<float>(sampleRate)));
            const float y = svf.processSample(x, mods.data());
            if (i > 1000)
                maxStop = std::max(maxStop, std::abs(y));
        }
        const float stopAttenDb = -20.0f * std::log10(maxStop);
        SPANDAN_ASSERT(stopAttenDb > 30.0f);
    }

    // 3. Resonance Peak Assertion at Q = 10.0 (peak > 1.0 at cutoff, bounded without runaway)
    {
        spandan::StateVariableFilter svf;
        svf.prepare(sampleRate);
        svf.setMode(spandan::StateVariableFilter::FilterMode::LowPass);
        svf.setCutoff(1000.0f);
        svf.setResonance(10.0f);

        float maxResonance = 0.0f;
        for (int i = 0; i < 8820; ++i)
        {
            const float x = std::sin(twoPi * 1000.0f * (static_cast<float>(i) / static_cast<float>(sampleRate)));
            const float y = svf.processSample(x, mods.data());
            SPANDAN_ASSERT(std::isfinite(y) && std::abs(y) < 50.0f);
            if (i > 4410)
                maxResonance = std::max(maxResonance, std::abs(y));
        }
        SPANDAN_ASSERT(maxResonance > 5.0f);
    }
}
