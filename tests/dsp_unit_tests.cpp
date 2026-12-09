#include <cassert>
#include <cmath>
#include <iostream>
#include <array>

#include "ModularCore.h"
#include "Oscillator.h"
#include "StateVariableFilter.h"
#include "ADSR.h"

static void testOscillator()
{
    spandan::Oscillator osc;
    osc.prepare(44100.0);
    osc.setBaseFrequency(440.0f);
    osc.setWaveform(spandan::Oscillator::WaveformType::Saw);

    std::array<float, static_cast<size_t>(spandan::ParameterID::Count)> mods{};

    // Phase boundary [0.0, 1.0) & amplitude [-1.0, 1.0] over 100,000 samples
    for (int i = 0; i < 100000; ++i)
    {
        const float sample = osc.processSample(0.0f, mods.data());
        assert(sample >= -1.0f && sample <= 1.0f);
        assert(osc.getPhase() >= 0.0f && osc.getPhase() < 1.0f);
    }

    // 1200 cents (+12 semitones) doubles frequency (phase increment doubles)
    osc.reset();
    osc.setBaseFrequency(100.0f);
    mods[static_cast<size_t>(spandan::ParameterID::Pitch)] = 12.0f; // +1 octave
    osc.processSample(0.0f, mods.data());
    const float expectedPhase = 200.0f / 44100.0f;
    assert(std::abs(osc.getPhase() - expectedPhase) < 1e-5f);

    std::cout << "[PASS] Oscillator tests\n";
}

static void testStateVariableFilter()
{
    spandan::StateVariableFilter svf;
    svf.prepare(44100.0);
    svf.setMode(spandan::StateVariableFilter::FilterMode::LowPass);
    svf.setCutoff(1000.0f);
    svf.setResonance(10.0f); // High Q stability check

    std::array<float, static_cast<size_t>(spandan::ParameterID::Count)> mods{};

    // 1. Dirac delta + rapid cutoff sweep: assert zero NaN/Inf
    for (int i = 0; i < 10000; ++i)
    {
        const float input = (i == 0) ? 1.0f : 0.0f;
        svf.setCutoff(20.0f + (19980.0f * (static_cast<float>(i % 100) / 100.0f)));
        const float out = svf.processSample(input, mods.data());
        assert(std::isfinite(out));
    }

    // 2\. Passband (100 Hz) vs Stopband (10 kHz) at 1000 Hz cutoff
    svf.reset();
    svf.setCutoff(1000.0f);
    svf.setResonance(0.707f);
    constexpr float kTwoPi = 6.28318530718f;
    float maxPass = 0.0f;
    float maxStop = 0.0f;
    for (int i = 0; i < 4410; ++i)
    {
        const float s = std::sin(kTwoPi * 100.0f * (static_cast<float>(i) / 44100.0f));
        const float y = svf.processSample(s, mods.data());
        if (i > 1000)
            maxPass = std::max(maxPass, std::abs(y));
    }

    svf.reset();
    for (int i = 0; i < 4410; ++i)
    {
        const float s = std::sin(kTwoPi * 10000.0f * (static_cast<float>(i) / 44100.0f));
        const float y = svf.processSample(s, mods.data());
        if (i > 1000)
            maxStop = std::max(maxStop, std::abs(y));
    }

    assert(maxPass > 0.9f);  // < 1 dB loss in passband
    assert(maxStop < 0.03f); // > 30 dB attenuation at 10 kHz

    std::cout << "[PASS] StateVariableFilter tests\n";
}
static void testADSR()
{
    spandan::ADSR env;
    env.prepare(44100.0);
    spandan::ADSR::Parameters p;
    p.attackTimeSeconds = 0.01f;
    p.decayTimeSeconds = 0.02f;
    p.sustainLevel = 0.5f;
    p.releaseTimeSeconds = 0.02f;
    env.setParameters(p);
    std::array<float, static_cast<size_t>(spandan::ParameterID::Count)> mods{};

    // Idle -> Attack
    assert(!env.isActive());
    env.noteOn();
    assert(env.isActive());
    assert(env.getState() == spandan::ADSR::State::Attack);

    // Run through Attack & Decay into Sustain
    float prev = 0.0f;
    for (int i = 0; i < 5000; ++i)
    {
        const float y = env.processSample(0.0f, mods.data());
        assert(y >= 0.0f && y <= 1.0f);
        if (env.getState() == spandan::ADSR::State::Decay)
            assert(y <= prev + 1e-6f); // Monotonic decay
        prev = y;
    }
    assert(env.getState() == spandan::ADSR::State::Sustain);
    assert(std::abs(env.getOutput() - 0.5f) < 1e-4f);

    // Sustain -> Release -> Idle
    env.noteOff();
    assert(env.getState() == spandan::ADSR::State::Release);

    for (int i = 0; i < 10000; ++i)
        env.processSample(0.0f, mods.data());

    assert(!env.isActive());
    assert(env.getOutput() == 0.0f);

    std::cout << "[PASS] ADSR tests\n";
}

int main()
{
    testOscillator();
    testStateVariableFilter();
    testADSR();
    std::cout << "[PASS] All DSP tests\n";
    return 0;
}
