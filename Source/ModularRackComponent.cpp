#include "ModularRackComponent.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace spandan
{
    namespace
    {
        constexpr int HEADER_HEIGHT = 30;
        constexpr int EMPTY_CARD_HEIGHT = 60;
        constexpr int COLLAPSED_CARD_HEIGHT = 40;
        constexpr int OSC_CARD_HEIGHT = 236;
        constexpr int ACTIVE_CARD_HEIGHT = 148;
        constexpr int RIGHT_RAIL_WIDTH = 36;
        constexpr int CARD_GAP = 8;
    } // namespace

    ModuleSlotCard::ModuleSlotCard(juce::AudioProcessorValueTreeState &apvtsRef, size_t index)
        : apvts(apvtsRef), slotIndex(index)
    {
        const auto typeParamId = "slot_" + juce::String(slotIndex) + "_type";
        const auto bypassParamId = "slot_" + juce::String(slotIndex) + "_bypass";

        slotTitleLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        slotTitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xff1e5631));
        addAndMakeVisible(slotTitleLabel);

        // Expand / Collapse (-) / (+)
        collapseButton.setTooltip("Collapse Module");
        collapseButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xffe2f5e8));
        collapseButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff1e5631));
        collapseButton.onClick = [this]()
        {
            collapsed = !collapsed;
            collapseButton.setButtonText(collapsed ? "+" : "-");
            collapseButton.setTooltip(collapsed ? "Expand Module" : "Collapse Module");
            rebuildModuleControls();

            if (auto *rack = findParentComponentOfClass<ModularRackComponent>())
                rack->resized();
        };
        addChildComponent(collapseButton);

        // Power ON/OFF
        bypassButton.setClickingTogglesState(true);
        bypassButton.setTooltip("Toggle Module Power (ON / OFF)");
        bypassButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2e8b57));
        bypassButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        bypassButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff9ca3af));
        bypassButton.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff374151));
        bypassButton.onClick = [this]()
        {
            bypassButton.setButtonText(bypassButton.getToggleState() ? "OFF" : "ON");
            repaint();
        };
        addChildComponent(bypassButton);

        bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            apvts, bypassParamId, bypassButton);
        bypassButton.setButtonText(bypassButton.getToggleState() ? "OFF" : "ON");

        // Remove [X]
        removeButton.setTooltip("Remove Module");
        removeButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0x18c0392b));
        removeButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0x44e74c3c));
        removeButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffb03a2e));
        removeButton.onClick = [this]()
        {
            ModularBrowserComponent::assignModuleType(apvts, slotIndex, ModuleType::Empty);
        };
        addChildComponent(removeButton);

        emptyAddButton.onClick = [this]()
        {
            ModularBrowserComponent::showModuleMenu(&emptyAddButton, apvts, slotIndex);
        };
        addChildComponent(emptyAddButton);

        // Mix knob (used by Filter / ADSR)
        configureRotarySlider(mixSlider, mixLabel, "Mix");
        mixSlider.setDoubleClickReturnValue(true, 1.0);
        mixSlider.setTooltip("Dry / Wet Mix (0% - 100%)");
        mixSlider.textFromValueFunction = [](double v)
        {
            return juce::String(juce::roundToInt(v * 100.0)) + "%";
        };
        mixSlider.valueFromTextFunction = [](const juce::String &text)
        {
            return text.trimCharactersAtEnd("% ").getDoubleValue() / 100.0;
        };

        // Signal, Volume, and Unison Blend
        waveformComboBox.addItemList({"Sine", "Saw", "Square/Pulse", "Triangle", "Noise"}, 1);
        waveformComboBox.onChange = [this]()
        {
            updateWaveformContext();
            if (currentType == ModuleType::Oscillator && !collapsed && !visualizerBounds.isEmpty())
                repaint(visualizerBounds);
        };
        addChildComponent(waveformComboBox);

        configureRotarySlider(volumeSlider, volumeLabel, "Volume");
        volumeSlider.setDoubleClickReturnValue(true, 0.5);
        volumeSlider.textFromValueFunction = [](double v)
        {
            return juce::String(juce::roundToInt(v * 100.0)) + "%";
        };
        volumeSlider.valueFromTextFunction = [](const juce::String &text)
        {
            return text.trimCharactersAtEnd("% ").getDoubleValue() / 100.0;
        };

        configureRotarySlider(unisonBlendSlider, unisonBlendLabel, "Blend");
        unisonBlendSlider.setDoubleClickReturnValue(true, 1.0);
        unisonBlendSlider.setTooltip("Unison Side-Voice Blend (0% - 100%)");
        unisonBlendSlider.textFromValueFunction = [](double v)
        {
            return juce::String(juce::roundToInt(v * 100.0)) + "%";
        };
        unisonBlendSlider.valueFromTextFunction = [](const juce::String &text)
        {
            return text.trimCharactersAtEnd("% ").getDoubleValue() / 100.0;
        };

        // Vertical Stack (Octave, Cents, Detune %, Pulse Width)
        configureStepperSlider(octaveSlider, octaveLabel, "Octave", 0.0);
        octaveSlider.textFromValueFunction = [](double v)
        {
            const int oct = juce::roundToInt(v);
            return (oct > 0 ? "+" : "") + juce::String(oct) + " oct";
        };

        configureStepperSlider(fineTuneSlider, fineTuneLabel, "Cents", 0.0);
        fineTuneSlider.textFromValueFunction = [](double v)
        {
            const int ct = juce::roundToInt(v);
            return (ct > 0 ? "+" : "") + juce::String(ct) + " ct";
        };

        configureHorizontalSlider(detuneSlider, detuneLabel, "Detune %", 0.0);
        detuneSlider.textFromValueFunction = [](double v)
        {
            return juce::String(juce::roundToInt(v * 100.0)) + "%";
        };
        detuneSlider.valueFromTextFunction = [](const juce::String &text)
        {
            return text.trimCharactersAtEnd("% ").getDoubleValue() / 100.0;
        };

        configureHorizontalSlider(pulseWidthSlider, pulseWidthLabel, "Pulse Width", 0.5);

        // Filter & ADSR controls
        filterTypeComboBox.addItemList({"Low-Pass", "High-Pass", "Band-Pass", "Notch"}, 1);
        addChildComponent(filterTypeComboBox);

        configureRotarySlider(cutoffSlider, cutoffLabel, "Cutoff");
        configureRotarySlider(resonanceSlider, resonanceLabel, "Resonance");

        configureRotarySlider(attackSlider, attackLabel, "Attack");
        configureRotarySlider(decaySlider, decayLabel, "Decay");
        configureRotarySlider(sustainSlider, sustainLabel, "Sustain");
        configureRotarySlider(releaseSlider, releaseLabel, "Release");

        // Repaint visualizer on Oscillator parameter changes
        auto repaintVisualizer = [this]()
        {
            if (currentType == ModuleType::Oscillator && !collapsed && !visualizerBounds.isEmpty())
                repaint(visualizerBounds);
        };
        volumeSlider.onValueChange = repaintVisualizer;
        unisonBlendSlider.onValueChange = repaintVisualizer;
        detuneSlider.onValueChange = repaintVisualizer;
        pulseWidthSlider.onValueChange = repaintVisualizer;

        apvts.addParameterListener(typeParamId, this);
        apvts.addParameterListener(bypassParamId, this);
        rebuildModuleControls();
    }

    ModuleSlotCard::~ModuleSlotCard()
    {
        apvts.removeParameterListener("slot_" + juce::String(slotIndex) + "_type", this);
        apvts.removeParameterListener("slot_" + juce::String(slotIndex) + "_bypass", this);
        cancelPendingUpdate();
    }

    void ModuleSlotCard::configureRotarySlider(juce::Slider &slider, juce::Label &label, const juce::String &text)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
        addChildComponent(slider);

        label.setText(text, juce::dontSendNotification);
        label.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        label.setColour(juce::Label::textColourId, juce::Colour(0xff8b4513));
        label.setJustificationType(juce::Justification::centred);
        addChildComponent(label);

        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff1e5631));
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xffe2f5e8));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0x662e8b57));
    }

    void ModuleSlotCard::configureStepperSlider(juce::Slider &slider, juce::Label &label,
                                                const juce::String &text, double defaultVal)
    {
        slider.setSliderStyle(juce::Slider::IncDecButtons);
        slider.setIncDecButtonsMode(juce::Slider::incDecButtonsDraggable_Vertical);
        slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 64, 22);
        slider.setDoubleClickReturnValue(true, defaultVal);
        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff1e5631));
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xffe2f5e8));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0x882e8b57));
        addChildComponent(slider);

        label.setText(text, juce::dontSendNotification);
        label.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        label.setColour(juce::Label::textColourId, juce::Colour(0xff8b4513));
        label.setJustificationType(juce::Justification::centredLeft);
        addChildComponent(label);
    }

    void ModuleSlotCard::configureHorizontalSlider(juce::Slider &slider, juce::Label &label,
                                                   const juce::String &text, double defaultVal)
    {
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
        slider.setDoubleClickReturnValue(true, defaultVal);
        slider.setColour(juce::Slider::trackColourId, juce::Colour(0xff2e8b57));
        slider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xffd7efe0));
        slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffb8860b));
        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff1e5631));
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xffe2f5e8));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0x882e8b57));
        addChildComponent(slider);

        label.setText(text, juce::dontSendNotification);
        label.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        label.setColour(juce::Label::textColourId, juce::Colour(0xff8b4513));
        label.setJustificationType(juce::Justification::centredLeft);
        addChildComponent(label);
    }

    void ModuleSlotCard::updateWaveformContext()
    {
        const int waveIdx = juce::roundToInt(
            apvts.getRawParameterValue(getParamId(ParameterID::Waveform))->load());

        const bool isNoise = (waveIdx == 4);
        const bool pwApplicable = (waveIdx != 0 && !isNoise);
        const bool pitchedApplicable = !isNoise;

        // Pulse Width: disabled & "N/A" on Sine (0) and Noise (4)
        pulseWidthSlider.setEnabled(pwApplicable);
        pulseWidthSlider.setAlpha(pwApplicable ? 1.0f : 0.45f);
        pulseWidthLabel.setAlpha(pwApplicable ? 1.0f : 0.55f);

        if (pwApplicable)
        {
            pulseWidthSlider.textFromValueFunction = [](double v)
            {
                return juce::String(v, 2);
            };
        }
        else
        {
            pulseWidthSlider.textFromValueFunction = [](double)
            {
                return juce::String("N/A");
            };
        }
        pulseWidthSlider.updateText();

        // Pitch & Unison controls: disabled & "N/A" on Noise (4)
        const float sliderAlpha = pitchedApplicable ? 1.0f : 0.45f;
        const float labelAlpha = pitchedApplicable ? 1.0f : 0.55f;

        for (auto *s : {&octaveSlider, &fineTuneSlider, &detuneSlider, &unisonBlendSlider})
        {
            s->setEnabled(pitchedApplicable);
            s->setAlpha(sliderAlpha);
        }

        for (auto *l : {&octaveLabel, &fineTuneLabel, &detuneLabel, &unisonBlendLabel})
            l->setAlpha(labelAlpha);

        if (pitchedApplicable)
        {
            octaveSlider.textFromValueFunction = [](double v)
            {
                const int oct = juce::roundToInt(v);
                return (oct > 0 ? "+" : "") + juce::String(oct) + " oct";
            };
            fineTuneSlider.textFromValueFunction = [](double v)
            {
                const int ct = juce::roundToInt(v);
                return (ct > 0 ? "+" : "") + juce::String(ct) + " ct";
            };
            detuneSlider.textFromValueFunction = [](double v)
            {
                return juce::String(juce::roundToInt(v * 100.0)) + "%";
            };
            unisonBlendSlider.textFromValueFunction = [](double v)
            {
                return juce::String(juce::roundToInt(v * 100.0)) + "%";
            };
        }
        else
        {
            auto naFormatter = [](double)
            { return juce::String("N/A"); };
            octaveSlider.textFromValueFunction = naFormatter;
            fineTuneSlider.textFromValueFunction = naFormatter;
            detuneSlider.textFromValueFunction = naFormatter;
            unisonBlendSlider.textFromValueFunction = naFormatter;
        }

        octaveSlider.updateText();
        fineTuneSlider.updateText();
        detuneSlider.updateText();
        unisonBlendSlider.updateText();
    }

    juce::String ModuleSlotCard::getParamId(ParameterID parameterId) const
    {
        return "slot_" + juce::String(slotIndex) + "_param_" + juce::String(static_cast<int>(parameterId));
    }

    void ModuleSlotCard::parameterChanged(const juce::String &, float)
    {
        triggerAsyncUpdate();
    }

    void ModuleSlotCard::handleAsyncUpdate()
    {
        rebuildModuleControls();

        if (auto *rack = findParentComponentOfClass<ModularRackComponent>())
            rack->resized();
    }

    int ModuleSlotCard::getPreferredHeight() const noexcept
    {
        if (currentType == ModuleType::Empty)
            return EMPTY_CARD_HEIGHT;

        if (collapsed)
            return COLLAPSED_CARD_HEIGHT;

        return (currentType == ModuleType::Oscillator) ? OSC_CARD_HEIGHT : ACTIVE_CARD_HEIGHT;
    }

    void ModuleSlotCard::rebuildModuleControls()
    {
        const int typeIndex = juce::roundToInt(
            apvts.getRawParameterValue("slot_" + juce::String(slotIndex) + "_type")->load());
        currentType = static_cast<ModuleType>(std::clamp(typeIndex, 0, 3));

        comboAttachment.reset();
        mixAttachment.reset();
        for (auto &attachment : sliderAttachments)
            attachment.reset();

        for (auto *comp : std::initializer_list<juce::Component *>{
                 &emptyAddButton, &collapseButton, &bypassButton, &removeButton,
                 &mixSlider, &mixLabel,
                 &waveformComboBox, &volumeSlider, &volumeLabel,
                 &unisonBlendSlider, &unisonBlendLabel,
                 &octaveSlider, &octaveLabel, &fineTuneSlider, &fineTuneLabel,
                 &detuneSlider, &detuneLabel, &pulseWidthSlider, &pulseWidthLabel,
                 &filterTypeComboBox, &cutoffSlider, &resonanceSlider, &cutoffLabel, &resonanceLabel,
                 &attackSlider, &decaySlider, &sustainSlider, &releaseSlider,
                 &attackLabel, &decayLabel, &sustainLabel, &releaseLabel})
        {
            comp->setVisible(false);
        }

        juce::String moduleName = "EMPTY";
        if (currentType == ModuleType::Oscillator)
            moduleName = "OSC";
        else if (currentType == ModuleType::Filter)
            moduleName = "SVF FILTER";
        else if (currentType == ModuleType::ADSR)
            moduleName = "ADSR ENVELOPE";

        slotTitleLabel.setText("SLOT " + juce::String(slotIndex + 1) + "  |  " + moduleName,
                               juce::dontSendNotification);

        bypassButton.setButtonText(bypassButton.getToggleState() ? "OFF" : "ON");

        if (currentType == ModuleType::Empty)
        {
            emptyAddButton.setVisible(true);
            resized();
            repaint();
            return;
        }

        collapseButton.setVisible(true);
        bypassButton.setVisible(true);
        removeButton.setVisible(true);

        if (collapsed)
        {
            resized();
            repaint();
            return;
        }

        if (currentType == ModuleType::Oscillator)
        {
            for (auto *comp : std::initializer_list<juce::Component *>{
                     &waveformComboBox, &volumeSlider, &volumeLabel,
                     &unisonBlendSlider, &unisonBlendLabel,
                     &octaveSlider, &octaveLabel, &fineTuneSlider, &fineTuneLabel,
                     &detuneSlider, &detuneLabel, &pulseWidthSlider, &pulseWidthLabel})
            {
                comp->setVisible(true);
            }

            comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                apvts, getParamId(ParameterID::Waveform), waveformComboBox);

            sliderAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Level), volumeSlider);

            sliderAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Octave), octaveSlider);

            sliderAttachments[2] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::FineTune), fineTuneSlider);

            sliderAttachments[3] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::UnisonDetune), detuneSlider);

            sliderAttachments[4] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::PulseWidth), pulseWidthSlider);

            sliderAttachments[5] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::UnisonBlend), unisonBlendSlider);

            updateWaveformContext();
        }
        else if (currentType == ModuleType::Filter)
        {
            mixSlider.setVisible(true);
            mixLabel.setVisible(true);
            mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Mix), mixSlider);

            filterTypeComboBox.setVisible(true);
            cutoffSlider.setVisible(true);
            cutoffLabel.setVisible(true);
            resonanceSlider.setVisible(true);
            resonanceLabel.setVisible(true);

            comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                apvts, getParamId(ParameterID::FilterType), filterTypeComboBox);

            sliderAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Cutoff), cutoffSlider);

            sliderAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Resonance), resonanceSlider);
        }
        else if (currentType == ModuleType::ADSR)
        {
            mixSlider.setVisible(true);
            mixLabel.setVisible(true);
            mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Mix), mixSlider);

            attackSlider.setVisible(true);
            attackLabel.setVisible(true);
            decaySlider.setVisible(true);
            decayLabel.setVisible(true);
            sustainSlider.setVisible(true);
            sustainLabel.setVisible(true);
            releaseSlider.setVisible(true);
            releaseLabel.setVisible(true);

            sliderAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Attack), attackSlider);

            sliderAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Decay), decaySlider);

            sliderAttachments[2] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Sustain), sustainSlider);

            sliderAttachments[3] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Release), releaseSlider);
        }

        resized();
        repaint();
    }

    void ModuleSlotCard::paint(juce::Graphics &g)
    {
        auto bounds = getLocalBounds().toFloat();

        g.setColour(juce::Colour(0xeeffffff));
        g.fillRoundedRectangle(bounds, 6.0f);

        if (currentType == ModuleType::Empty || !collapsed)
        {
            juce::Path headerBar;
            headerBar.addRoundedRectangle(bounds.getX(), bounds.getY(), bounds.getWidth(),
                                          static_cast<float>(HEADER_HEIGHT), 6.0f, 6.0f, true, true, false, false);
            g.setColour(juce::Colour(0x182e8b57));
            g.fillPath(headerBar);

            g.setColour(juce::Colour(0xffb8860b));
            g.drawHorizontalLine(HEADER_HEIGHT, bounds.getX(), bounds.getRight());
        }
        else
        {
            g.setColour(juce::Colour(0x182e8b57));
            g.fillRoundedRectangle(bounds, 6.0f);
        }

        g.setColour(juce::Colour(0xff2e8b57));
        g.drawRoundedRectangle(bounds, 6.0f, 1.5f);

        if (currentType == ModuleType::Oscillator && !collapsed && !visualizerBounds.isEmpty())
            paintOscillatorVisualizer(g, visualizerBounds);
    }

    void ModuleSlotCard::paintOverChildren(juce::Graphics &g)
    {
        if (currentType != ModuleType::Empty && bypassButton.getToggleState())
        {
            auto dimBounds = getLocalBounds().toFloat().reduced(2.0f);
            dimBounds.removeFromRight(collapsed ? 96.0f : static_cast<float>(RIGHT_RAIL_WIDTH));

            g.setColour(juce::Colour(0x99f0fdf4));
            g.fillRoundedRectangle(dimBounds, 6.0f);
        }
    }

    void ModuleSlotCard::paintOscillatorVisualizer(juce::Graphics &g, juce::Rectangle<int> bounds) const
    {
        const auto area = bounds.toFloat();

        g.setColour(juce::Colour(0xffe8f5ec));
        g.fillRoundedRectangle(area, 4.0f);

        g.setColour(juce::Colour(0xff2e8b57));
        g.drawRoundedRectangle(area, 4.0f, 1.0f);

        // horizontal zero-crossing center axis line
        const float centerY = area.getCentreY();
        g.setColour(juce::Colour(0x381e5631));
        g.drawHorizontalLine(juce::roundToInt(centerY), area.getX() + 2.0f, area.getRight() - 2.0f);

        const int waveIdx = std::clamp(
            juce::roundToInt(apvts.getRawParameterValue(getParamId(ParameterID::Waveform))->load()), 0, 4);
        const float pw = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::PulseWidth))->load(), 0.05f, 0.95f);
        const float level = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::Level))->load(), 0.0f, 1.0f);
        const float detune = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::UnisonDetune))->load(), 0.0f, 1.0f);
        const float blend = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::UnisonBlend))->load(), 0.0f, 1.0f);
        const int rawUnisonVoices = juce::roundToInt(
            apvts.getRawParameterValue(getParamId(ParameterID::UnisonVoices))->load());
        const int unisonVoices = (rawUnisonVoices > 1) ? std::clamp(rawUnisonVoices, 2, 8)
                                                       : (detune > 0.005f ? 5 : 1);

        const float amplitudeScale = (area.getHeight() * 0.36f) * level;
        const float drawX = area.getX() + 6.0f;
        const float drawW = juce::jmax(10.0f, area.getWidth() - 12.0f);
        const int numPoints = std::clamp(static_cast<int>(drawW), 64, 256);

        auto evalSample = [waveIdx, pw](float phase, int pointIdx) -> float
        {
            float p = phase - std::floor(phase);
            if (p < 0.0f)
                p += 1.0f;

            const float warped = (p < pw)
                                     ? 0.5f * (p / pw)
                                     : 0.5f + 0.5f * ((p - pw) / (1.0f - pw));

            switch (waveIdx)
            {
            case 0:
                return std::sin(p * (2.0f * 3.14159265358979323846f));
            case 1:
                return (2.0f * warped) - 1.0f;
            case 2:
                return (p < pw) ? 1.0f : -1.0f;
            case 3:
                return (2.0f * std::abs((2.0f * warped) - 1.0f)) - 1.0f;
            case 4:
            {
                uint32_t h = static_cast<uint32_t>(pointIdx + 1) * 1664525u + 1013904223u;
                h ^= (h >> 16);
                return (static_cast<float>(h & 0xFFFFu) / 32767.5f) - 1.0f;
            }
            default:
                return 0.0f;
            }
        };

        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(bounds.reduced(1));

        // translucent Dark Gold unison ghost traces when Detune % > 0%
        if (unisonVoices > 1 && waveIdx != 4 && blend > 0.01f)
        {
            const float ghostAlpha = 0.15f + (0.40f * blend);
            g.setColour(juce::Colour(0xffb8860b).withAlpha(ghostAlpha));

            for (int v = 0; v < unisonVoices; ++v)
            {
                const float normPos = (2.0f * static_cast<float>(v) / static_cast<float>(unisonVoices - 1)) - 1.0f;
                const float phaseOffset = normPos * detune * 0.18f;

                juce::Path ghostPath;
                for (int i = 0; i < numPoints; ++i)
                {
                    const float normX = static_cast<float>(i) / static_cast<float>(numPoints - 1);
                    const float x = drawX + (normX * drawW);
                    const float y = centerY - (evalSample(normX + phaseOffset, i) * amplitudeScale);

                    if (i == 0)
                        ghostPath.startNewSubPath(x, y);
                    else
                        ghostPath.lineTo(x, y);
                }
                g.strokePath(ghostPath, juce::PathStrokeType(1.0f));
            }
        }

        juce::Path primaryPath;
        for (int i = 0; i < numPoints; ++i)
        {
            const float normX = static_cast<float>(i) / static_cast<float>(numPoints - 1);
            const float x = drawX + (normX * drawW);
            const float y = centerY - (evalSample(normX, i) * amplitudeScale);

            if (i == 0)
                primaryPath.startNewSubPath(x, y);
            else
                primaryPath.lineTo(x, y);
        }

        g.setColour(juce::Colour(0xff2e8b57));
        g.strokePath(primaryPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Wavetable label at bottom-center
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.setColour(juce::Colour(0xaa1e5631));
        g.drawText("Wavetable", bounds.reduced(4, 3).removeFromBottom(16), juce::Justification::centred, false);
    }

    void ModuleSlotCard::resized()
    {
        auto area = getLocalBounds();
        visualizerBounds = {};

        if (currentType == ModuleType::Empty)
        {
            auto header = area.removeFromTop(HEADER_HEIGHT).reduced(8, 4);
            slotTitleLabel.setBounds(header);
            emptyAddButton.setBounds(area.reduced(10, 4).withSizeKeepingCentre(140, 24));
            return;
        }

        if (collapsed)
        {
            auto strip = area.reduced(8, 8);
            removeButton.setBounds(strip.removeFromRight(26));
            strip.removeFromRight(4);
            bypassButton.setBounds(strip.removeFromRight(32));
            strip.removeFromRight(4);
            collapseButton.setBounds(strip.removeFromRight(26));
            strip.removeFromRight(8);
            slotTitleLabel.setBounds(strip);
            return;
        }

        // Dedicated Right-Rail (~36px wide)
        auto rightRail = area.removeFromRight(RIGHT_RAIL_WIDTH).reduced(4, 6);
        collapseButton.setBounds(rightRail.removeFromTop(24));
        rightRail.removeFromTop(6);
        bypassButton.setBounds(rightRail.removeFromTop(24));
        removeButton.setBounds(rightRail.removeFromBottom(24));

        // Header
        auto header = area.removeFromTop(HEADER_HEIGHT).reduced(8, 4);
        slotTitleLabel.setBounds(header);

        auto body = area.reduced(8, 6);

        auto layoutKnob = [](juce::Rectangle<int> cell, juce::Slider &slider, juce::Label &label)
        {
            label.setBounds(cell.removeFromBottom(14));
            slider.setBounds(cell);
        };

        if (currentType == ModuleType::Oscillator)
        {
            const int totalW = body.getWidth();
            auto col1 = body.removeFromLeft(juce::roundToInt(totalW * 0.24f)).reduced(4, 0);
            auto col2 = body.removeFromLeft(juce::roundToInt(totalW * 0.30f)).reduced(6, 0);
            visualizerBounds = body.reduced(4, 2); // Col 3 (~46% of remaining body)

            // Signal ComboBox + Vertical stack of Volume & Blend
            waveformComboBox.setBounds(col1.removeFromTop(26));
            col1.removeFromTop(6);
            const int knobH = col1.getHeight() / 2;
            layoutKnob(col1.removeFromTop(knobH), volumeSlider, volumeLabel);
            layoutKnob(col1, unisonBlendSlider, unisonBlendLabel);

            // Clean 4-row vertical stack (Octave, Cents, Detune %, Pulse Width)
            const int rowH = col2.getHeight() / 4;
            auto layoutRow = [](juce::Rectangle<int> row, juce::Label &label, juce::Slider &slider)
            {
                auto r = row.reduced(0, 4);
                label.setBounds(r.removeFromTop(14));
                slider.setBounds(r);
            };

            layoutRow(col2.removeFromTop(rowH), octaveLabel, octaveSlider);
            layoutRow(col2.removeFromTop(rowH), fineTuneLabel, fineTuneSlider);
            layoutRow(col2.removeFromTop(rowH), detuneLabel, detuneSlider);
            layoutRow(col2, pulseWidthLabel, pulseWidthSlider);
        }
        else if (currentType == ModuleType::Filter)
        {
            layoutKnob(body.removeFromRight(68), mixSlider, mixLabel);

            auto left = body.removeFromLeft(130);
            filterTypeComboBox.setBounds(left.withSizeKeepingCentre(122, 26));

            const int knobWidth = body.getWidth() / 2;
            layoutKnob(body.removeFromLeft(knobWidth), cutoffSlider, cutoffLabel);
            layoutKnob(body, resonanceSlider, resonanceLabel);
        }
        else if (currentType == ModuleType::ADSR)
        {
            layoutKnob(body.removeFromRight(68), mixSlider, mixLabel);

            const int knobWidth = body.getWidth() / 4;
            layoutKnob(body.removeFromLeft(knobWidth), attackSlider, attackLabel);
            layoutKnob(body.removeFromLeft(knobWidth), decaySlider, decayLabel);
            layoutKnob(body.removeFromLeft(knobWidth), sustainSlider, sustainLabel);
            layoutKnob(body, releaseSlider, releaseLabel);
        }
    }

    //==============================================================================
    ModularRackComponent::ModularRackComponent(juce::AudioProcessorValueTreeState &apvtsRef)
    {
        rackViewport.setViewedComponent(&rackContainer, false);
        rackViewport.setScrollBarsShown(true, false);
        addAndMakeVisible(rackViewport);

        for (size_t i = 0; i < MAX_MODULE_SLOTS; ++i)
        {
            slotCards[i] = std::make_unique<ModuleSlotCard>(apvtsRef, i);
            rackContainer.addAndMakeVisible(*slotCards[i]);
        }
    }

    void ModularRackComponent::paint(juce::Graphics &g)
    {
        g.setColour(juce::Colour(0x142e8b57));
        g.drawRoundedRectangle(getLocalBounds().toFloat(), 6.0f, 1.0f);
    }

    void ModularRackComponent::resized()
    {
        rackViewport.setBounds(getLocalBounds());

        const int cardWidth = juce::jmax(200, rackViewport.getMaximumVisibleWidth() - 12);
        int yOffset = 6;

        for (size_t i = 0; i < MAX_MODULE_SLOTS; ++i)
        {
            const int cardHeight = slotCards[i]->getPreferredHeight();
            slotCards[i]->setBounds(6, yOffset, cardWidth, cardHeight);
            yOffset += cardHeight + CARD_GAP;
        }

        rackContainer.setSize(cardWidth + 12, yOffset);
    }

} // namespace spandan
