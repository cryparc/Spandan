#include "TestHarness.h"
#include "ADSR.h"
#include "ModularCore.h"

#include <array>
#include <cmath>

void runAdsrTests()
{
    constexpr double sampleRate = 44100.0;
    std::array<float, static_cast<size_t>(spandan::ParameterID::Count)> mods{};

    spandan::ADSR env;
    env.prepare(sampleRate);

    spandan::ADSR::Parameters p;
    p.attackTimeSeconds = 0.01f; // 441 samples
    p.decayTimeSeconds = 0.05f;  // 2205 samples
    p.sustainLevel = 0.50f;
    p.releaseTimeSeconds = 0.02f; // 882 samples
    env.setParameters(p);

    // 1. Initial Idle state
    SPANDAN_ASSERT(env.getState() == spandan::ADSR::State::Idle);
    SPANDAN_ASSERT(!env.isActive());

    // 2. Note On -> Attack overshoot accuracy (±1 sample of 441 samples)
    env.noteOn();
    SPANDAN_ASSERT(env.getState() == spandan::ADSR::State::Attack);

    int attackSamples = 0;
    while (env.getState() == spandan::ADSR::State::Attack && attackSamples < 2000)
    {
        env.processSample(0.0f, mods.data());
        ++attackSamples;
    }
    const int expectedAttackSamples = static_cast<int>(std::round(p.attackTimeSeconds * sampleRate));
    SPANDAN_ASSERT(std::abs(attackSamples - expectedAttackSamples) <= 1);
    SPANDAN_ASSERT(env.getState() == spandan::ADSR::State::Decay);

    // 3. Monotonic Decay Property (y[n] <= y[n - 1] until Sustain)
    float prevOut = env.getOutput();
    int safety = 0;
    while (env.getState() == spandan::ADSR::State::Decay && safety < 20000)
    {
        const float curOut = env.processSample(0.0f, mods.data());
        SPANDAN_ASSERT(curOut <= prevOut + 1e-6f);
        prevOut = curOut;
        ++safety;
    }
    SPANDAN_ASSERT(env.getState() == spandan::ADSR::State::Sustain);
    SPANDAN_ASSERT(std::abs(env.getOutput() - p.sustainLevel) < 1e-5f);

    // 4. Note Off -> Release -> Idle + Zero Tail Assertion
    env.noteOff();
    SPANDAN_ASSERT(env.getState() == spandan::ADSR::State::Release);

    safety = 0;
    while (env.isActive() && safety < 20000)
    {
        env.processSample(0.0f, mods.data());
        ++safety;
    }
    SPANDAN_ASSERT(env.getState() == spandan::ADSR::State::Idle);
    SPANDAN_ASSERT(!env.isActive());
    SPANDAN_ASSERT(env.getOutput() == 0.0f);
}
