#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "OscilloscopeComponent.h"
#include "CyberJungleLookAndFeel.h"
#include "ModularRackComponent.h"

namespace spandan
{
  class SpandanAudioProcessorEditor : public juce::AudioProcessorEditor
  {
  public:
    SpandanAudioProcessorEditor(SpandanAudioProcessor &);
    ~SpandanAudioProcessorEditor() override;

    void paint(juce::Graphics &) override;
    void resized() override;

  private:
    SpandanAudioProcessor &audioProcessor;

    OscilloscopeComponent oscilloscopeComponent;
    CyberJungleLookAndFeel cyberJungleLookAndFeel;

    ModularRackComponent modularRackComponent{audioProcessor.apvts};

    juce::MidiKeyboardComponent keyboardComponent{audioProcessor.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard};

    juce::ComboBox osc1WaveformSelector;
    juce::ComboBox osc2WaveformSelector;
    juce::ComboBox filterTypeSelector;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osc1WaveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osc2WaveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterTypeAttachment;

    void drawCyberPanel(juce::Graphics &g, juce::Rectangle<int> bounds, const juce::String &title);
    void drawCyberJungleArt(juce::Graphics &g);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpandanAudioProcessorEditor)
  };
}
