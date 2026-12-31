#pragma once

#include <JuceHeader.h>
#include <array>
#include <memory>

#include "ModularCore.h"
#include "ModularBrowserComponent.h"

namespace spandan
{

    class ModuleSlotCard : public juce::Component,
                           private juce::AudioProcessorValueTreeState::Listener,
                           private juce::AsyncUpdater
    {
    public:
        ModuleSlotCard(juce::AudioProcessorValueTreeState &apvtsRef, size_t index);
        ~ModuleSlotCard() override;

        void paint(juce::Graphics &g) override;
        void paintOverChildren(juce::Graphics &g) override;
        void resized() override;

        [[nodiscard]] int getPreferredHeight() const noexcept;

    private:
        void parameterChanged(const juce::String &parameterID, float newValue) override;
        void handleAsyncUpdate() override;

        void rebuildModuleControls();
        void configureRotarySlider(juce::Slider &slider, juce::Label &label, const juce::String &text);
        juce::String getParamId(ParameterID parameterId) const;

        juce::AudioProcessorValueTreeState &apvts;
        size_t slotIndex{0};
        ModuleType currentType{ModuleType::Empty};

        bool collapsed{false};

        // Header bar
        juce::Label slotTitleLabel;
        juce::TextButton moduleSelectButton{"+ MODULE"};
        juce::TextButton collapseButton{"-"};
        juce::TextButton bypassButton{"I/O"};
        juce::TextButton removeButton{"X"};
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
            bypassAttachment;

        // Mix controls
        juce::Slider mixSlider;
        juce::Label mixLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

        // Empty state add button
        juce::TextButton emptyAddButton{"+ Add Module"};

        // Oscillator controls
        juce::ComboBox waveformComboBox;
        juce::Slider octaveSlider;
        juce::Slider detuneSlider;
        juce::Slider pulseWidthSlider;
        juce::Slider volumeSlider;
        juce::Slider unisonBlendSlider;
        juce::Slider semitoneSlider;
        juce::Slider fineTuneSlider;
        juce::Slider unisonVoicesSlider;

        juce::Label volumeLabel, octaveLabel, semitoneLabel, fineTuneLabel;
        juce::Label unisonVoicesLabel, detuneLabel, unisonBlendLabel, pulseWidthLabel;

        juce::Rectangle<int> visualizerBounds;

        // Filter controls
        juce::ComboBox filterTypeComboBox;
        juce::Slider cutoffSlider;
        juce::Slider resonanceSlider;
        juce::Label cutoffLabel, resonanceLabel;

        // ADSR controls
        juce::Slider attackSlider;
        juce::Slider decaySlider;
        juce::Slider sustainSlider;
        juce::Slider releaseSlider;
        juce::Label attackLabel, decayLabel, sustainLabel, releaseLabel;

        // APVTS attachments
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 8> sliderAttachments;

        void paintOscillatorVisualizer(juce::Graphics &g, juce::Rectangle<int> bounds) const;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleSlotCard)
    };

    class ModularRackComponent : public juce::Component
    {
    public:
        explicit ModularRackComponent(juce::AudioProcessorValueTreeState &apvtsRef);
        ~ModularRackComponent() override = default;

        void paint(juce::Graphics &g) override;
        void resized() override;

    private:
        juce::Viewport rackViewport;
        juce::Component rackContainer;
        std::array<std::unique_ptr<ModuleSlotCard>, MAX_MODULE_SLOTS> slotCards;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModularRackComponent)
    };

}
