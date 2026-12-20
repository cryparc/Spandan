/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <JuceHeader.h>
#include <cmath>
#include <algorithm>

namespace spandan
{

    //==============================================================================
    SpandanAudioProcessor::SpandanAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
        : AudioProcessor(BusesProperties()
#if !JucePlugin_IsMidiEffect
#if !JucePlugin_IsSynth
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
                             ),
          apvts(*this, nullptr, "Parameters", createParameterLayout())

#endif
    {
    }

    //==============================================================================
    SpandanAudioProcessor::~SpandanAudioProcessor()
    {
    }

    //==============================================================================
    const juce::String SpandanAudioProcessor::getName() const
    {
        return "Spandan";
    }

    bool SpandanAudioProcessor::acceptsMidi() const
    {
#if JucePlugin_WantsMidiInput
        return true;
#else
        return false;
#endif
    }

    bool SpandanAudioProcessor::producesMidi() const
    {
#if JucePlugin_ProducesMidiOutput
        return true;
#else
        return false;
#endif
    }

    bool SpandanAudioProcessor::isMidiEffect() const
    {
#if JucePlugin_IsMidiEffect
        return true;
#else
        return false;
#endif
    }

    double SpandanAudioProcessor::getTailLengthSeconds() const
    {
        return 0.0;
    }

    int SpandanAudioProcessor::getNumPrograms()
    {
        return 1;
    }

    int SpandanAudioProcessor::getCurrentProgram()
    {
        return 0;
    }

    void SpandanAudioProcessor::setCurrentProgram(int index)
    {
        juce::ignoreUnused(index);
    }

    const juce::String SpandanAudioProcessor::getProgramName(int index)
    {
        juce::ignoreUnused(index);
        return {};
    }

    void SpandanAudioProcessor::changeProgramName(int index, const juce::String &newName)
    {
        juce::ignoreUnused(index, newName);
    }

    //==============================================================================
    void SpandanAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
    {
        juce::ignoreUnused(samplesPerBlock);

        updateGraphFromAPVTS();
        voiceManager.prepare(sampleRate);
        voiceManager.setGraphDefinition(&activeGraph);
    }

    void SpandanAudioProcessor::releaseResources()
    {
    }

#ifndef JucePlugin_PreferredChannelConfigurations
    bool SpandanAudioProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
    {
#if JucePlugin_IsMidiEffect
        juce::ignoreUnused(layouts);
        return true;
#else
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono() && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;

#if !JucePlugin_IsSynth
        if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
            return false;
#endif

        return true;
#endif
    }
#endif

    //==============================================================================
    namespace
    {
        juce::NormalisableRange<float> getRangeForParameterID(spandan::ParameterID parameterId)
        {
            switch (parameterId)
            {
            case spandan::ParameterID::Pitch:
                return {-24.0f, 24.0f, 12.0f}; // Octave steps in semitones

            case spandan::ParameterID::FineTune:
                return {-100.0f, 100.0f, 0.1f}; // Cents

            case spandan::ParameterID::Waveform:
                return {0.0f, 4.0f, 1.0f}; // 0..4

            case spandan::ParameterID::PulseWidth:
                return {0.05f, 0.95f, 0.01f};

            case spandan::ParameterID::Cutoff:
                return {20.0f, 20000.0f, 1.0f, 0.3f};

            case spandan::ParameterID::Resonance:
                return {0.5f, 10.0f, 0.01f};

            case spandan::ParameterID::FilterType:
                return {0.0f, 3.0f, 1.0f}; // 0..3

            case spandan::ParameterID::Attack:
                return {0.001f, 5.0f, 0.001f, 0.4f};

            case spandan::ParameterID::Decay:
                return {0.001f, 5.0f, 0.001f, 0.4f};

            case spandan::ParameterID::Sustain:
                return {0.0f, 1.0f, 0.01f};

            case spandan::ParameterID::Release:
                return {0.001f, 5.0f, 0.001f, 0.4f};

            case spandan::ParameterID::Drive:
                return {0.0f, 1.0f, 0.01f};

            case spandan::ParameterID::Level:
                return {0.0f, 1.0f, 0.01f};

            case spandan::ParameterID::Pan:
                return {-1.0f, 1.0f, 0.01f};

            case spandan::ParameterID::ModAmount:
                return {-1.0f, 1.0f, 0.01f};

            case spandan::ParameterID::Octave:
                return juce::NormalisableRange<float>(-4.0f, 4.0f, 1.0f);

            case spandan::ParameterID::Semitone:
                return juce::NormalisableRange<float>(-12.0f, 12.0f, 1.0f);

            case spandan::ParameterID::UnisonVoices:
                return juce::NormalisableRange<float>(1.0f, 8.0f, 1.0f);

            case spandan::ParameterID::UnisonDetune:
                return juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f);

            case spandan::ParameterID::UnisonBlend:
                return juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f);

            case spandan::ParameterID::Mix:
                return juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f);

            default:
                return {0.0f, 1.0f, 0.01f};
            }
        }

        float getDefaultForParameterID(size_t slotIndex, spandan::ParameterID parameterId)
        {
            switch (parameterId)
            {
            case spandan::ParameterID::Pitch:
                return 0.0f;

            case spandan::ParameterID::FineTune:
                return (slotIndex == 1) ? 7.0f : 0.0f;

            case spandan::ParameterID::Waveform:
                return (slotIndex == 1) ? 1.0f : 1.0f; // Saw

            case spandan::ParameterID::PulseWidth:
                return 0.5f;

            case spandan::ParameterID::Cutoff:
                return 2400.0f;

            case spandan::ParameterID::Resonance:
                return 0.707f;

            case spandan::ParameterID::FilterType:
                return 0.0f;

            case spandan::ParameterID::Attack:
                return 0.01f;

            case spandan::ParameterID::Decay:
                return 0.2f;

            case spandan::ParameterID::Sustain:
                return 0.75f;

            case spandan::ParameterID::Release:
                return 0.25f;

            case spandan::ParameterID::Level:
                return 0.5f;

            case spandan::ParameterID::Octave:
                return 0.0f;

            case spandan::ParameterID::Semitone:
                return 0.0f;

            case spandan::ParameterID::UnisonVoices:
                return 1.0f;

            case spandan::ParameterID::UnisonDetune:
                return 0.0f;

            case spandan::ParameterID::UnisonBlend:
                return 1.0f;

            case spandan::ParameterID::Mix:
                return 1.0f;

            default:
                return 0.0f;
            }
        }
    }

    //==============================================================================

    juce::AudioProcessorValueTreeState::ParameterLayout SpandanAudioProcessor::createParameterLayout()
    {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        const juce::StringArray moduleChoices{"Empty", "Oscillator", "Filter", "ADSR"};
        constexpr size_t paramCount = static_cast<size_t>(ParameterID::Count);

        for (size_t slotIndex = 0; slotIndex < MAX_MODULE_SLOTS; ++slotIndex)
        {
            int defaultTypeIndex = 0; // Empty

            if (slotIndex == 0 || slotIndex == 1)
                defaultTypeIndex = 1; // Oscillator

            else if (slotIndex == 2)
                defaultTypeIndex = 2; // Filter

            else if (slotIndex == 3)
                defaultTypeIndex = 3; // ADSR

            const auto slotPrefix = "slot_" + juce::String(slotIndex) + "_";

            params.push_back(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID{slotPrefix + "type", 1},
                "Slot " + juce::String(slotIndex + 1) + " Type",
                moduleChoices,
                defaultTypeIndex));

            params.push_back(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID{slotPrefix + "bypass", 1},
                "Slot " + juce::String(slotIndex + 1) + " Bypass",
                false));

            for (size_t paramIndex = 0; paramIndex < paramCount; ++paramIndex)
            {
                const auto paramIdEnum = static_cast<ParameterID>(paramIndex);

                params.push_back(std::make_unique<juce::AudioParameterFloat>(
                    juce::ParameterID{slotPrefix + "param_" + juce::String(paramIndex), 1},
                    "Slot " + juce::String(slotIndex + 1) + " Param " + juce::String(paramIndex),
                    getRangeForParameterID(paramIdEnum),
                    getDefaultForParameterID(slotIndex, paramIdEnum)));
            }
        }

        return {params.begin(), params.end()};
    }

    //==============================================================================

    void SpandanAudioProcessor::updateGraphFromAPVTS() noexcept
    {
        constexpr size_t paramCount = static_cast<size_t>(ParameterID::Count);

        for (size_t slotIndex = 0; slotIndex < MAX_MODULE_SLOTS; ++slotIndex)
        {
            const auto slotPrefix = "slot_" + juce::String(slotIndex) + "_";

            const int typeIndex = static_cast<int>(apvts.getRawParameterValue(slotPrefix + "type")->load());
            const bool isBypassed = apvts.getRawParameterValue(slotPrefix + "bypass")->load() > 0.5f;

            auto &slotConfig = activeGraph.moduleslots[slotIndex];
            slotConfig.type = static_cast<ModuleType>(std::clamp(typeIndex, 0, 3));
            slotConfig.isBypassed = isBypassed;

            for (size_t paramIndex = 0; paramIndex < paramCount; ++paramIndex)
            {
                slotConfig.baseParams[paramIndex] =
                    apvts.getRawParameterValue(slotPrefix + "param_" + juce::String(paramIndex))->load();
            }
        }
    }

    void SpandanAudioProcessor::getStateInformation(juce::MemoryBlock &destData)
    {
        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml(state.createXml());
        copyXmlToBinary(*xml, destData);
    }

    void SpandanAudioProcessor::setStateInformation(const void *data, int sizeInBytes)
    {
        std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
        if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        {
            apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
            updateGraphFromAPVTS();
        }
    }

    //==============================================================================
    void SpandanAudioProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midiMessages)
    {
        juce::ScopedNoDenormals noDenormals;

        const int numSamples = buffer.getNumSamples();

        keyboardState.processNextMidiBuffer(midiMessages, 0, buffer.getNumSamples(), true);

        auto totalNumInputChannels = getTotalNumInputChannels();
        auto totalNumOutputChannels = getTotalNumOutputChannels();

        for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
            buffer.clear(i, 0, buffer.getNumSamples());

        buffer.clear();

        updateGraphFromAPVTS();
        voiceManager.renderBlockWithHeadroom(buffer, midiMessages, 0, numSamples);

        constexpr float masterGain = 0.25f;
        buffer.applyGain(masterGain);

        for (int sample = 0; sample < numSamples; ++sample)
        {
            const float masterSample = buffer.getSample(0, sample);
            audioFifo.push({masterSample, masterSample, masterSample});
        }
    }

    //==============================================================================
    bool SpandanAudioProcessor::hasEditor() const
    {
        return true;
    }

    juce::AudioProcessorEditor *SpandanAudioProcessor::createEditor()
    {
        return new SpandanAudioProcessorEditor(*this);
    }
}
//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new spandan::SpandanAudioProcessor();
}
