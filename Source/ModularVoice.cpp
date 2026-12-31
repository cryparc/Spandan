#include "ModularVoice.h"
#include <algorithm>
#include <cmath>

namespace spandan
{
    void ModularVoice::prepare(double sampleRate) noexcept
    {
        for (size_t i = 0; i < MAX_MODULE_SLOTS; ++i)
        {
            voiceOscillators[i].prepare(sampleRate);
            voiceFilters[i].prepare(sampleRate);
            voiceEnvelopes[i].prepare(sampleRate);
        }
    }

    void ModularVoice::setGraphDefinition(const ModularGraphDefinition *graph) noexcept
    {
        activeGraph.store(graph, std::memory_order_release);
    }

    void ModularVoice::startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound *, int currentPitchWheelPosition)
    {
        noteVelocity = std::clamp(velocity, 0.0f, 1.0f);
        fundamentalHz = 440.0f * std::pow(2.0f, static_cast<float>(midiNoteNumber - 69) / 12.0f);
        notePitchNormalized = static_cast<float>(midiNoteNumber - 60) / 60.0f;

        // Tracking the NOTE AGE directly here in place of VoiceManager.h. This is always called whenever any voice starts
        static std::atomic<uint64_t> globalNoteAge{0};
        noteOnCounter = globalNoteAge.fetch_add(1, std::memory_order_relaxed) + 1;

        pitchWheelMoved(currentPitchWheelPosition);

        const bool isSteal = isVoiceActive();

        for (size_t i = 0; i < MAX_MODULE_SLOTS; ++i)
        {
            // Soft attack reset on stolen voices: preserve oscillator continuity if stolen otherwise reset phase cleanly for a fresh note.
            if (!isSteal)
                voiceOscillators[i].reset();

            voiceOscillators[i].setBaseFrequency(fundamentalHz);

            // ADSR::gate(true) transitions to Attack from the current outputLevel preventing DC pops when stealing an active voice.
            voiceEnvelopes[i].gate(true);
        }
    }

    void ModularVoice::stopNote(float, bool allowTailOff)
    {
        if (allowTailOff)
        {
            for (auto &env : voiceEnvelopes)
                env.gate(false);
        }
        else
        {
            for (auto &env : voiceEnvelopes)
                env.reset();
            clearCurrentNote();
        }
    }

    void ModularVoice::pitchWheelMoved(int newPitchWheelValue)
    {
        // +-2 semitones pitch bend range
        const float normalized = (static_cast<float>(newPitchWheelValue) - 8192.0f) / 8192.0f;
        pitchWheelSemitones = std::clamp(normalized, -1.0f, 1.0f) * 2.0f;
    }

    void ModularVoice::controllerMoved(int controllerNumber, int newControllerValue)
    {
        if (controllerNumber == 1) // Mod Wheel (CC #1)
        {
            modWheelValue = std::clamp(static_cast<float>(newControllerValue) / 127.0f, 0.0f, 1.0f);
        }
    }

    int ModularVoice::findPrimaryEnvelopeSlot(const ModularGraphDefinition &graph) const noexcept
    {
        for (size_t i = 0; i < MAX_MODULE_SLOTS; ++i)
        {
            if (graph.moduleslots[i].type == ModuleType::ADSR && !graph.moduleslots[i].isBypassed)
                return static_cast<int>(i);
        }
        return -1; // No active envelope found
    }

    bool ModularVoice::isInRelease() const noexcept
    {
        const auto *graph = activeGraph.load(std::memory_order_acquire);
        const int primarySlot = (graph != nullptr) ? findPrimaryEnvelopeSlot(*graph) : 0;
        const size_t idx = (primarySlot >= 0) ? static_cast<size_t>(primarySlot) : 0;

        return voiceEnvelopes[idx].getState() == ADSR::State::Release;
    }

    float ModularVoice::getEnvelopeLevel() const noexcept
    {
        const auto *graph = activeGraph.load(std::memory_order_acquire);
        const int primarySlot = (graph != nullptr) ? findPrimaryEnvelopeSlot(*graph) : 0;
        const size_t idx = (primarySlot >= 0) ? static_cast<size_t>(primarySlot) : 0;

        return voiceEnvelopes[idx].getOutput();
    }

    void ModularVoice::renderNextBlock(juce::AudioBuffer<float> &outputBuffer,
                                       int startSample,
                                       int numSamples)
    {
        if (!isVoiceActive())
            return;

        const auto *graph = activeGraph.load(std::memory_order_acquire);
        if (graph == nullptr)
            return;

        const int primaryEnvSlot = findPrimaryEnvelopeSlot(*graph);
        const int numChannels = outputBuffer.getNumChannels();

        for (int sample = 0; sample < numSamples; ++sample)
        {
            int adsrCount = 0;
            float adsr1Out = 0.0f;
            float adsr2Out = 0.0f;

            for (size_t slot = 0; slot < MAX_MODULE_SLOTS; ++slot)
            {
                const auto &cfg = graph->moduleslots[slot];

                if (cfg.type == ModuleType::ADSR && !cfg.isBypassed)
                {
                    voiceEnvelopes[slot].setAttackTime(cfg.baseParams[static_cast<size_t>(ParameterID::Attack)]);
                    voiceEnvelopes[slot].setDecayTime(cfg.baseParams[static_cast<size_t>(ParameterID::Decay)]);
                    voiceEnvelopes[slot].setSustainLevel(cfg.baseParams[static_cast<size_t>(ParameterID::Sustain)]);
                    voiceEnvelopes[slot].setReleaseTime(cfg.baseParams[static_cast<size_t>(ParameterID::Release)]);

                    const float envVal = voiceEnvelopes[slot].processSample(0.0f, nullptr);
                    if (adsrCount == 0)
                        adsr1Out = envVal;
                    else if (adsrCount == 1)
                        adsr2Out = envVal;
                    ++adsrCount;
                }
            }

            // Fallback primary envelope if no ADSR slot is configured in the rack
            float primaryEnvLevel = 1.0f;
            if (primaryEnvSlot >= 0)
            {
                const auto &env = voiceEnvelopes[static_cast<size_t>(primaryEnvSlot)];
                primaryEnvLevel = env.getOutput();

                if (primaryEnvLevel <= 0.0001f && !env.isActive())
                {
                    clearCurrentNote();
                    break;
                }
            }
            else
            {
                // Keep fallback slot 0 ticking so Note-Off still terminates the voice
                primaryEnvLevel = voiceEnvelopes[0].processSample(0.0f, nullptr);

                if (primaryEnvLevel <= 0.0001f && !voiceEnvelopes[0].isActive())
                {
                    clearCurrentNote();
                    break;
                }
            }

            modSourceValues.fill(0.0f);

            modSourceValues[static_cast<size_t>(ModSourceID::NotePitch)] = notePitchNormalized;
            modSourceValues[static_cast<size_t>(ModSourceID::Velocity)] = noteVelocity;
            modSourceValues[static_cast<size_t>(ModSourceID::ModWheel)] = modWheelValue;
            modSourceValues[static_cast<size_t>(ModSourceID::ADSR_1)] = adsr1Out;
            modSourceValues[static_cast<size_t>(ModSourceID::ADSR_2)] = adsr2Out;

            for (auto &slotOffsets : slotModOffsets)
                slotOffsets.fill(0.0f);

            for (size_t r = 0; r < MAX_MODULATION_ROUTES; ++r)
            {
                const auto &route = graph->routes[r];
                if (!route.isActive)
                    continue;

                if (route.targetSlot >= MAX_MODULE_SLOTS || route.source >= ModSourceID::Count || route.targetParam >= ParameterID::Count)
                    continue;

                const float srcVal = modSourceValues[static_cast<size_t>(route.source)];
                slotModOffsets[route.targetSlot][static_cast<size_t>(route.targetParam)] += srcVal * route.depth;
            }

            float voiceSample = 0.0f;

            for (size_t slot = 0; slot < MAX_MODULE_SLOTS; ++slot)
            {
                const auto &cfg = graph->moduleslots[slot];
                if (cfg.isBypassed || cfg.type == ModuleType::Empty)
                    continue;

                auto &modOffsets = slotModOffsets[slot];

                if (cfg.type == ModuleType::Oscillator)
                {
                    const float basePitchSemi = cfg.baseParams[static_cast<size_t>(ParameterID::Pitch)] + pitchWheelSemitones;
                    const float baseFineCents = cfg.baseParams[static_cast<size_t>(ParameterID::FineTune)];
                    const int octaveOffset = static_cast<int>(std::round(cfg.baseParams[static_cast<size_t>(ParameterID::Octave)]));
                    const int semitoneOffset = static_cast<int>(std::round(cfg.baseParams[static_cast<size_t>(ParameterID::Semitone)]));
                    const int unisonVoices = static_cast<int>(std::round(cfg.baseParams[static_cast<size_t>(ParameterID::UnisonVoices)]));
                    const float unisonDetune = cfg.baseParams[static_cast<size_t>(ParameterID::UnisonDetune)];
                    const float unisonBlend = cfg.baseParams[static_cast<size_t>(ParameterID::UnisonBlend)];
                    const int effectiveUnisonVoices = (unisonVoices > 1) ? unisonVoices : (unisonDetune > 0.005f ? 5 : 1);
                    const int waveformIndex = std::clamp(static_cast<int>(cfg.baseParams[static_cast<size_t>(ParameterID::Waveform)]), 0, 4);
                    const float pulseWidth = cfg.baseParams[static_cast<size_t>(ParameterID::PulseWidth)];
                    const float level = std::clamp(cfg.baseParams[static_cast<size_t>(ParameterID::Level)] + modOffsets[static_cast<size_t>(ParameterID::Level)], 0.0f, 1.0f);

                    modOffsets[static_cast<size_t>(ParameterID::Pitch)] += basePitchSemi;
                    modOffsets[static_cast<size_t>(ParameterID::FineTune)] += baseFineCents;

                    auto &osc = voiceOscillators[slot];
                    osc.setWaveform(static_cast<Oscillator::WaveformType>(waveformIndex));
                    osc.setPulseWidth(pulseWidth > 0.0f ? pulseWidth : 0.5f);
                    osc.setBaseFrequency(fundamentalHz);
                    osc.setOctave(octaveOffset);
                    osc.setSemitone(semitoneOffset);
                    osc.setUnisonVoices(effectiveUnisonVoices);
                    osc.setUnisonDetune(unisonDetune);
                    osc.setUnisonBlend(unisonBlend);

                    voiceSample += osc.processSample(0.0f, modOffsets.data()) * level;
                }
                else if (cfg.type == ModuleType::Filter)
                {
                    const int modeIdx = std::clamp(static_cast<int>(cfg.baseParams[static_cast<size_t>(ParameterID::FilterType)]), 0, 3);
                    const float cutoff = cfg.baseParams[static_cast<size_t>(ParameterID::Cutoff)];
                    const float resonance = cfg.baseParams[static_cast<size_t>(ParameterID::Resonance)];
                    const float mix = std::clamp(cfg.baseParams[static_cast<size_t>(ParameterID::Mix)] + modOffsets[static_cast<size_t>(ParameterID::Mix)], 0.0f, 1.0f);

                    auto &svf = voiceFilters[slot];
                    svf.setMode(static_cast<StateVariableFilter::FilterMode>(modeIdx));
                    svf.setCutoff(cutoff > 0.0f ? cutoff : 1000.0f);
                    svf.setResonance(resonance > 0.0f ? resonance : 0.707f);

                    const float wetSample = svf.processSample(voiceSample, modOffsets.data());
                    voiceSample = (voiceSample * (1.0f - mix)) + (wetSample * mix);
                }
            }

            const float outSample = voiceSample * primaryEnvLevel * noteVelocity;
            const int destSample = startSample + sample;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                outputBuffer.addSample(ch, destSample, outSample);
            }
        }
    }
}
