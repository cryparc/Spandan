#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cmath>

#include "ModularCore.h"
#include "Oscillator.h"
#include "StateVariableFilter.h"
#include "ADSR.h"

namespace spandan
{
    class ModularSound : public juce::SynthesiserSound
    {
    public:
        bool appliesToNote(int) override { return true; }
        bool appliesToChannel(int) override { return true; }
    };

    class ModularVoice : public juce::SynthesiserVoice
    {
    public:
        ModularVoice() noexcept = default;
        ~ModularVoice() override = default;

        bool canPlaySound(juce::SynthesiserSound *sound) override
        {
            return dynamic_cast<ModularSound *>(sound) != nullptr;
        }

        void prepare(double sampleRate) noexcept;
        void setGraphDefinition(const ModularGraphDefinition *graph) noexcept;

        void startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound *sound, int currentPitchWheelPosition) override;

        void stopNote(float velocity, bool allowTailOff) override;

        void pitchWheelMoved(int newPitchWheelValue) override;

        void controllerMoved(int controllerNumber, int newControllerValue) override;

        void renderNextBlock(juce::AudioBuffer<float> &outputBuffer, int startSample, int numSamples) override;

        // Voice stealing inspection
        [[nodiscard]] bool isInRelease() const noexcept;
        [[nodiscard]] float getEnvelopeLevel() const noexcept;
        [[nodiscard]] uint64_t getNoteOnAge() const noexcept { return noteOnCounter; }
        void setNoteOnAge(uint64_t age) noexcept { noteOnCounter = age; }

    private:
        // Pre-allocated voice-local DSP engine banks
        std::array<Oscillator, MAX_MODULE_SLOTS> voiceOscillators;
        std::array<StateVariableFilter, MAX_MODULE_SLOTS> voiceFilters;
        std::array<ADSR, MAX_MODULE_SLOTS> voiceEnvelopes;

        // Pre-allocated per-sample modulation scratch buffers
        std::array<float, static_cast<size_t>(ModSourceID::Count)> modSourceValues{};
        std::array<std::array<float, static_cast<size_t>(ParameterID::Count)>, MAX_MODULE_SLOTS> slotModOffsets{};

        std::atomic<const ModularGraphDefinition *> activeGraph{nullptr};

        float fundamentalHz{440.0f};
        float noteVelocity{0.0f};
        float notePitchNormalized{0.0f};
        float modWheelValue{0.0f};
        float pitchWheelSemitones{0.0f};
        uint64_t noteOnCounter{0};

        [[nodiscard]] int findPrimaryEnvelopeSlot(const ModularGraphDefinition &graph) const noexcept;
    };
}
