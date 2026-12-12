#pragma once

#include <JuceHeader.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

#include "ModularCore.h"
#include "ModularVoice.h"

namespace spandan
{
    class VoiceManager : public juce::Synthesiser
    {
    public:
        VoiceManager() noexcept = default;
        ~VoiceManager() noexcept = default;

        void prepare(double sampleRate) noexcept
        {
            setCurrentPlaybackSampleRate(sampleRate);
            clearVoices();
            clearSounds();

            addSound(new ModularSound());

            for (size_t i = 0; i < MAX_POLYPHONY; ++i)
            {
                auto *voice = new ModularVoice();
                voice->prepare(sampleRate);
                voice->setGraphDefinition(currentGraph);
                voicePool[i] = voice;
                addVoice(voice); // Ownership transferred to juce::Synthesiser
            }
            noteAgeCounter = 0;
        }

        void setGraphDefinition(const ModularGraphDefinition *graph) noexcept
        {
            currentGraph = graph;
            for (auto *voice : voicePool)
            {
                if (voice != nullptr)
                    voice->setGraphDefinition(graph);
            }
        }

        void renderBlockWithHeadroom(juce::AudioBuffer<float> &outputBuffer, const juce::MidiBuffer &midiMessages, int startSample, int numSamples)
        {
            renderNextBlock(outputBuffer, midiMessages, startSample, numSamples);

            int activeCount = 0;

            for (const auto *voice : voicePool)
            {
                if (voice != nullptr && voice->isVoiceActive())
                    ++activeCount;
            }

            if (activeCount > 1)
            {
                const float headroomScale = 1.0f / std::sqrt(static_cast<float>(activeCount));
                outputBuffer.applyGain(startSample, numSamples, headroomScale);
            }
        }

    protected:
        juce::SynthesiserVoice *findFreeVoice(juce::SynthesiserSound *soundToPlay, int midiChannel, int midiNoteNumber, bool stealIfNoneAvailable) const override
        {
            juce::ignoreUnused(midiChannel, midiNoteNumber);

            // Search for an IDLE voice
            for (auto *voice : voicePool)
            {
                if (voice != nullptr && voice->canPlaySound(soundToPlay) && !voice->isVoiceActive())
                    return voice;
            }

            if (!stealIfNoneAvailable)
                return nullptr;

            // Find a voice in RELEASE stage with the lowest envelope level
            ModularVoice *lowestReleaseVoice = nullptr;
            float lowestLevel = std::numeric_limits<float>::max();

            for (auto *voice : voicePool)
            {
                if (voice != nullptr && voice->canPlaySound(soundToPlay) && voice->isInRelease())
                {
                    const float level = voice->getEnvelopeLevel();
                    if (level < lowestLevel)
                    {
                        lowestLevel = level;
                        lowestReleaseVoice = voice;
                    }
                }
            }

            if (lowestReleaseVoice != nullptr)
                return lowestReleaseVoice;

            // Fallback: steal the oldest active voice
            ModularVoice *oldestVoice = nullptr;
            uint64_t oldestAge = std::numeric_limits<uint64_t>::max();

            for (auto *voice : voicePool)
            {
                if (voice != nullptr && voice->canPlaySound(soundToPlay))
                {
                    if (voice->getNoteOnAge() < oldestAge)
                    {
                        oldestAge = voice->getNoteOnAge();
                        oldestVoice = voice;
                    }
                }
            }
            return oldestVoice;
        }

    private:
        std::array<ModularVoice *, MAX_POLYPHONY>
            voicePool{};
        const ModularGraphDefinition *currentGraph{nullptr};
        uint64_t noteAgeCounter{0};
    };
}
