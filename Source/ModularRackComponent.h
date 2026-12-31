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
        void updateWaveformContext();
        void configureRotarySlider(juce::Slider &slider, juce::Label &label, const juce::String &text);
        void configureStepperSlider(juce::Slider &slider, juce::Label &label, const juce::String &text, double defaultVal);
        void configureHorizontalSlider(juce::Slider &slider, juce::Label &label, const juce::String &text, double defaultVal);
        void paintOscillatorVisualizer(juce::Graphics &g, juce::Rectangle<int> bounds) const;
        juce::String getParamId(ParameterID parameterId) const;

        juce::AudioProcessorValueTreeState &apvts;
        size_t slotIndex{0};
        ModuleType currentType{ModuleType::Empty};
        bool collapsed{false};

        // Header bar & Right-rail utilities (Col 4)
        juce::Label slotTitleLabel;
        juce::TextButton collapseButton{"-"};
        juce::TextButton bypassButton{"ON"};
        juce::TextButton removeButton{"X"};
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

        // Empty state add button
        juce::TextButton emptyAddButton{"+ Add Module"};

        // Base Mix knob (used by Filter / ADSR)
        juce::Slider mixSlider;
        juce::Label mixLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

        // Oscillator controls (Col 1 & Col 2)
        juce::ComboBox waveformComboBox;
        juce::Slider volumeSlider;
        juce::Slider unisonBlendSlider;
        juce::Slider octaveSlider;
        juce::Slider fineTuneSlider; // Cents
        juce::Slider detuneSlider;   // Unipolar 0% - 100%
        juce::Slider pulseWidthSlider;
        juce::Label volumeLabel, unisonBlendLabel, octaveLabel, fineTuneLabel, detuneLabel, pulseWidthLabel;

        // Col 3 reserved bounds for live waveform visualizer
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
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> sliderAttachments;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleSlotCard)
    };

    //==============================================================================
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

} // namespace spandan
