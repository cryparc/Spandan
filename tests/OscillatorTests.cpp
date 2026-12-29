#include "TestHarness.h"
#include "Oscillator.h"
#include "ModularCore.h"

#include <array>
#include <cmath>

void runOscillatorTests()
{
    constexpr double sampleRate = 44100.0;
    std::array<float, static_cast<size_t>(spandan::ParameterID::Count)> mods{};

    // 1. Phase Boundary Wrap [0.0, 1.0) across multiple frequencies
    {
        spandan::Oscillator osc;
        osc.prepare(sampleRate);
        for (float freq : {27.5f, 440.0f, 3520.0f, 12000.0f})
        {
            osc.reset();
            osc.setBaseFrequency(freq);
            osc.setWaveform(spandan::Oscillator::WaveformType::Saw);
            for (int i = 0; i < 100000; ++i)
            {
                const float s = osc.processSample(0.0f, mods.data());
                SPANDAN_ASSERT(s >= -1.0f && s <= 1.0f);
                SPANDAN_ASSERT(osc.getPhase() >= 0.0f && osc.getPhase() < 1.0f);
            }
        }
    }

    // 2. Cents Detuning Precision (+1200 cents = 2.0 * f0)
    {
        spandan::Oscillator osc;
        osc.prepare(sampleRate);
        osc.setBaseFrequency(100.0f);
        mods[static_cast<size_t>(spandan::ParameterID::Pitch)] = 12.0f; // +1200 cents
        osc.processSample(0.0f, mods.data());

        const float expectedPhase = 200.0f / static_cast<float>(sampleRate);
        SPANDAN_ASSERT(std::abs(osc.getPhase() - expectedPhase) < 1e-5f);
        mods.fill(0.0f);
    }

    // 3. Amplitude Extremities across Sine, Saw, Square, Triangle
    {
        using WF = spandan::Oscillator::WaveformType;
        for (WF wf : {WF::Sine, WF::Saw, WF::Square, WF::Triangle})
        {
            spandan::Oscillator osc;
            osc.prepare(sampleRate);
            osc.setBaseFrequency(440.0f);
            osc.setWaveform(wf);
            for (int i = 0; i < 4410; ++i)
            {
                const float s = osc.processSample(0.0f, mods.data());
                SPANDAN_ASSERT(s >= -1.0f && s <= 1.0f);
            }
        }
    }

    // 4. DC Offset Suppression across exact integer cycles (fs = 44100, f0 = 441 Hz -> 100 samples/cycle)
    {
        using WF = spandan::Oscillator::WaveformType;
        for (WF wf : {WF::Saw, WF::Square})
        {
            spandan::Oscillator osc;
            osc.prepare(sampleRate);
            osc.setBaseFrequency(441.0f);
            osc.setWaveform(wf);

            double sum = 0.0;
            constexpr int numSamples = 10000; // 100 exact cycles
            for (int i = 0; i < numSamples; ++i)
                sum += static_cast<double>(osc.processSample(0.0f, mods.data()));

            const double mean = sum / static_cast<double>(numSamples);
            SPANDAN_ASSERT(std::abs(mean) < 0.02); // Sawtooth discrete ramp has -1/N = -0.01 mean
        }
    }

    const std::array<spandan::Oscillator::WaveformType, 4> waves = {
        spandan::Oscillator::WaveformType::Sine,
        spandan::Oscillator::WaveformType::Saw,
        spandan::Oscillator::WaveformType::Square,
        spandan::Oscillator::WaveformType::Triangle};

    const std::array<float, 5> pulseWidths = {0.05f, 0.25f, 0.50f, 0.75f, 0.95f};
    {
        spandan::Oscillator osc;
        osc.prepare(sampleRate);
        std::array<float, static_cast<size_t>(spandan::ParameterID::Count)> zeroMods{};

        // +1 Octave doubles frequency
        osc.reset();
        osc.setBaseFrequency(100.0f);
        osc.setWaveform(spandan::Oscillator::WaveformType::Saw);
        osc.setOctave(1);
        osc.setSemitone(0);
        osc.setFineTune(0.0f);
        osc.setUnisonVoices(1);
        osc.processSample(0.0f, zeroMods.data());
        SPANDAN_ASSERT(std::abs(osc.getPhase() - (200.0f / 44100.0f)) < 1e-5f,
                       "Octave +1 did not double phase increment");

        // Unison sweep: voices 1..8, detune 0..1, blend 0..1 stay finite and in [-1, 1]
        osc.setOctave(0);
        for (int voices : {1, 2, 4, 8})
        {
            for (float detune : {0.0f, 0.5f, 1.0f})
            {
                for (float blend : {0.0f, 0.5f, 1.0f})
                {
                    osc.reset();
                    osc.setBaseFrequency(220.0f);
                    osc.setUnisonVoices(voices);
                    osc.setUnisonDetune(detune);
                    osc.setUnisonBlend(blend);

                    for (int s = 0; s < 512; ++s)
                    {
                        const float out = osc.processSample(0.0f, zeroMods.data());
                        SPANDAN_ASSERT(std::isfinite(out), "Unison produced non-finite sample");
                        SPANDAN_ASSERT(out >= -1.0f && out <= 1.0f, "Unison sample exceeded [-1, 1]");
                    }
                }
            }
        }
    }
}
