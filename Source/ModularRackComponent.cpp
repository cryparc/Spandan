#include "ModularRackComponent.h"

namespace spandan
{
    namespace
    {
        constexpr int HEADER_HEIGHT = 32;
        constexpr int EMPTY_CARD_HEIGHT = 64;
        constexpr int ACTIVE_CARD_HEIGHT = 136;
        constexpr int CARD_GAP = 8;
        constexpr int COLLAPSED_CARD_HEIGHT = 44;
        constexpr int RIGHT_RAIL_WIDTH = 40;
    }

    ModuleSlotCard::ModuleSlotCard(juce::AudioProcessorValueTreeState &apvtsRef, size_t index)
        : apvts(apvtsRef), slotIndex(index)
    {
        const auto typeParamId = "slot_" + juce::String(slotIndex) + "_type";
        const auto bypassParamId = "slot_" + juce::String(slotIndex) + "_bypass";

        slotTitleLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        slotTitleLabel.setColour(juce::Label::textColourId, juce::Colour(0xff1e5631));
        addAndMakeVisible(slotTitleLabel);

        moduleSelectButton.onClick = [this]()
        {
            ModularBrowserComponent::showModuleMenu(&moduleSelectButton, apvts, slotIndex);
        };

        addAndMakeVisible(moduleSelectButton);

        // Expand / Collapse
        collapseButton.setTooltip("Collapse Module");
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

        // Bypass
        bypassButton.setClickingTogglesState(true);
        bypassButton.setTooltip("Bypass Module");
        bypassButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffb8860b));
        bypassButton.onClick = [this]()
        { repaint(); };
        addChildComponent(bypassButton);

        bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            apvts, bypassParamId, bypassButton);

        // Remove
        removeButton.setTooltip("Remove Module");
        removeButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0x22c0392b));
        removeButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffb03a2e));
        removeButton.onClick = [this]()
        {
            ModularBrowserComponent::assignModuleType(apvts, slotIndex, ModuleType::Empty);
        };
        addChildComponent(removeButton);

        // Mix Knob
        configureRotarySlider(mixSlider, mixLabel, "MIX");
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

        // Empty button
        emptyAddButton.onClick = [this]()
        {
            ModularBrowserComponent::showModuleMenu(&emptyAddButton, apvts, slotIndex);
        };

        addChildComponent(emptyAddButton);

        // waveformCombobox + filterTypeComboBox
        waveformComboBox.addItemList({"Sine", "Saw", "Square", "Triangle", "Pulse"}, 1);
        addChildComponent(waveformComboBox);

        filterTypeComboBox.addItemList({"Low-Pass", "High-Pass", "Band-Pass", "Notch"}, 1);
        addChildComponent(filterTypeComboBox);

        // configureNumeric Pitch box
        auto configureNumericBox = [this](juce::Slider &slider, juce::Label &label, const juce::String &text, double defaultVal, const juce::String &suffix = {})
        {
            slider.setSliderStyle(juce::Slider::LinearBarVertical);
            slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 18);
            slider.setDoubleClickReturnValue(true, defaultVal);

            if (suffix.isNotEmpty())
                slider.setTextValueSuffix(suffix);

            slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff1e5631));
            slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xffe2f5e8));
            slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0x662e8b57));
            addChildComponent(slider);

            label.setText(text, juce::dontSendNotification);
            label.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            label.setColour(juce::Label::textColourId, juce::Colour(0xff8b4513));
            label.setJustificationType(juce::Justification::centred);
            addChildComponent(label);
        };

        // volume
        configureRotarySlider(volumeSlider, volumeLabel, "VOL");
        volumeSlider.setDoubleClickReturnValue(true, 0.5);
        volumeSlider.textFromValueFunction = [](double v)
        { return juce::String(juce::roundToInt(v * 100.0)) + "%"; };

        // serum type pitch system
        configureNumericBox(octaveSlider, octaveLabel, "OCT", 0.0);
        configureNumericBox(semitoneSlider, semitoneLabel, "SEMI", 0.0);
        configureNumericBox(fineTuneSlider, fineTuneLabel, "FINE", 0.0, " ct");

        // unison control
        configureNumericBox(unisonVoicesSlider, unisonVoicesLabel, "UNISON", 1.0);

        configureRotarySlider(detuneSlider, detuneLabel, "DETUNE");
        detuneSlider.setDoubleClickReturnValue(true, 0.0);

        configureRotarySlider(unisonBlendSlider, unisonBlendLabel, "BLEND");
        unisonBlendSlider.setDoubleClickReturnValue(true, 1.0);
        unisonBlendSlider.textFromValueFunction = [](double v)
        { return juce::String(juce::roundToInt(v * 100.0)) + "%"; };

        // pulse width
        configureRotarySlider(pulseWidthSlider, pulseWidthLabel, "PW");
        pulseWidthSlider.setDoubleClickReturnValue(true, 0.5);

        // Filter + ADSR
        configureRotarySlider(cutoffSlider, cutoffLabel, "CUTOFF");
        configureRotarySlider(resonanceSlider, resonanceLabel, "RESONANCE");

        configureRotarySlider(attackSlider, attackLabel, "ATTACK");
        configureRotarySlider(decaySlider, decayLabel, "DECAY");
        configureRotarySlider(sustainSlider, sustainLabel, "SUSTAIN");
        configureRotarySlider(releaseSlider, releaseLabel, "RELEASE");

        auto repaintVisualizer = [this]()
        {
            if (currentType == ModuleType::Oscillator && !collapsed && !visualizerBounds.isEmpty())
                repaint(visualizerBounds);
        };

        waveformComboBox.onChange = repaintVisualizer;
        volumeSlider.onValueChange = repaintVisualizer;
        mixSlider.onValueChange = repaintVisualizer;
        pulseWidthSlider.onValueChange = repaintVisualizer;
        unisonVoicesSlider.onValueChange = repaintVisualizer;
        detuneSlider.onValueChange = repaintVisualizer;
        unisonBlendSlider.onValueChange = repaintVisualizer;

        apvts.addParameterListener(typeParamId, this);
        rebuildModuleControls();
    }

    ModuleSlotCard::~ModuleSlotCard()
    {
        apvts.removeParameterListener("slot_" + juce::String(slotIndex) + "_type", this);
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

    // height for Oscillator cards
    constexpr int OSC_CARD_HEIGHT = 224;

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
        const int typeIndex = static_cast<int>(
            apvts.getRawParameterValue("slot_" + juce::String(slotIndex) + "_type")->load());
        currentType = static_cast<ModuleType>(std::clamp(typeIndex, 0, 3));

        mixAttachment.reset();
        comboAttachment.reset();
        for (auto &attachment : sliderAttachments)
            attachment.reset();

        for (auto *comp : std::initializer_list<juce::Component *>{
                 &emptyAddButton, &collapseButton, &bypassButton, &removeButton,
                 &mixSlider, &mixLabel, &waveformComboBox, &octaveSlider,
                 &detuneSlider, &pulseWidthSlider, &octaveLabel, &detuneLabel,
                 &pulseWidthLabel, &filterTypeComboBox, &cutoffSlider, &resonanceSlider,
                 &cutoffLabel, &resonanceLabel, &attackSlider, &decaySlider, &sustainSlider,
                 &releaseSlider, &attackLabel, &decayLabel, &sustainLabel, &releaseLabel})
        {
            comp->setVisible(false);
        }

        juce::String moduleName = "EMPTY";

        if (currentType == ModuleType::Oscillator)
        {
            for (auto *comp : std::initializer_list<juce::Component *>{
                     &waveformComboBox,
                     &volumeSlider, &volumeLabel,
                     &octaveSlider, &octaveLabel,
                     &semitoneSlider, &semitoneLabel,
                     &fineTuneSlider, &fineTuneLabel,
                     &unisonVoicesSlider, &unisonVoicesLabel,
                     &detuneSlider, &detuneLabel,
                     &unisonBlendSlider, &unisonBlendLabel,
                     &pulseWidthSlider, &pulseWidthLabel})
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
                apvts, getParamId(ParameterID::Semitone), semitoneSlider);

            sliderAttachments[3] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::FineTune), fineTuneSlider);

            sliderAttachments[4] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::UnisonVoices), unisonVoicesSlider);

            sliderAttachments[5] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::UnisonDetune), detuneSlider);

            sliderAttachments[6] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::UnisonBlend), unisonBlendSlider);

            sliderAttachments[7] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::PulseWidth), pulseWidthSlider);
        }

        else if (currentType == ModuleType::Filter)
            moduleName = "SVF FILTER";

        else if (currentType == ModuleType::ADSR)
            moduleName = "ADSR ENVELOPE";

        slotTitleLabel.setText("SLOT " + juce::String(slotIndex + 1) + "  |  " + moduleName,
                               juce::dontSendNotification);
        moduleSelectButton.setButtonText(currentType == ModuleType::Empty ? "+ ADD" : "SWAP / DEL");

        if (currentType == ModuleType::Empty)
        {
            emptyAddButton.setVisible(true);
            resized();
            repaint();
            return;
        }

        // If Active always shows utilities
        collapseButton.setVisible(true);
        bypassButton.setVisible(true);
        removeButton.setVisible(true);

        // If Collapsed Everything hidden
        if (collapsed)
        {
            resized();
            repaint();
            return;
        }

        // If expanded shows all individual controls
        mixSlider.setVisible(true);
        mixLabel.setVisible(true);
        mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, getParamId(ParameterID::Mix), mixSlider);

        if (currentType == ModuleType::Oscillator)
        {
            waveformComboBox.setVisible(true);
            octaveSlider.setVisible(true);
            octaveLabel.setVisible(true);
            detuneSlider.setVisible(true);
            detuneLabel.setVisible(true);
            pulseWidthSlider.setVisible(true);
            pulseWidthLabel.setVisible(true);

            comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                apvts, getParamId(ParameterID::Waveform), waveformComboBox);

            sliderAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::Pitch), octaveSlider);

            sliderAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::FineTune), detuneSlider);

            sliderAttachments[2] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, getParamId(ParameterID::PulseWidth), pulseWidthSlider);
        }

        else if (currentType == ModuleType::Filter)
        {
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

        if (currentType == ModuleType::Oscillator && !collapsed && !visualizerBounds.isEmpty())
            paintOscillatorVisualizer(g, visualizerBounds);

        else
        {
            // Collapsed 44 px bar subtle tint no horizontal cut line
            g.setColour(juce::Colour(0x182e8b57));
            g.fillRoundedRectangle(bounds, 6.0f);
        }

        g.setColour(juce::Colour(0xff2e8b57));
        g.drawRoundedRectangle(bounds, 6.0f, 1.5f);
    }

    void ModuleSlotCard::paintOverChildren(juce::Graphics &g)
    {
        if (currentType != ModuleType::Empty && bypassButton.getToggleState())
        {
            auto dimBounds = getLocalBounds().toFloat().reduced(2.0f);
            if (!collapsed)
                dimBounds.removeFromRight(static_cast<float>(RIGHT_RAIL_WIDTH));
            else
                dimBounds.removeFromRight(94.0f);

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

        const float centerY = area.getCentreY();
        g.setColour(juce::Colour(0x261e5631));
        g.drawHorizontalLine(juce::roundToInt(centerY), area.getX() + 1.0f, area.getRight() - 1.0f);

        // Read live Oscillator parameters from APVTS
        const int waveIdx = std::clamp(
            static_cast<int>(apvts.getRawParameterValue(getParamId(ParameterID::Waveform))->load()), 0, 4);

        const float pw = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::PulseWidth))->load(), 0.01f, 0.99f);

        const float level = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::Level))->load(), 0.0f, 1.0f);

        const float mix = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::Mix))->load(), 0.0f, 1.0f);

        const int unisonVoices = std::clamp(
            static_cast<int>(std::round(apvts.getRawParameterValue(getParamId(ParameterID::UnisonVoices))->load())), 1, 8);

        const float detune = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::UnisonDetune))->load(), 0.0f, 1.0f);

        const float blend = std::clamp(
            apvts.getRawParameterValue(getParamId(ParameterID::UnisonBlend))->load(), 0.0f, 1.0f);

        const float amplitudeScale = (area.getHeight() * 0.42f) * level * mix;
        const float drawX = area.getX() + 4.0f;
        const float drawW = juce::jmax(10.0f, area.getWidth() - 8.0f);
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
            case 0: // Sine
                return std::sin(warped * (2.0f * 3.14159265358979323846f));
            case 1: // Saw
                return (2.0f * warped) - 1.0f;
            case 2: // Square
                return (p < pw) ? 1.0f : -1.0f;
            case 3: // Triangle
                return (2.0f * std::abs((2.0f * warped) - 1.0f)) - 1.0f;
            case 4: // Noise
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

        g.reduceClipRegion(bounds.reduced(1)); // Draw Unison ghost traces in translucent Dark Gold when Unison > 1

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

        // primary center trace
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
    }

    void ModuleSlotCard::resized()
    {
        auto area = getLocalBounds();

        if (currentType == ModuleType::Empty)
        {
            auto header = area.removeFromTop(HEADER_HEIGHT).reduced(6, 4);
            moduleSelectButton.setBounds(header.removeFromRight(96));
            slotTitleLabel.setBounds(header);
            auto body = area.reduced(10, 6);
            emptyAddButton.setBounds(body.withSizeKeepingCentre(140, 24));
            return;
        }

        if (collapsed)
        {
            auto strip = area.reduced(6, 10);
            removeButton.setBounds(strip.removeFromRight(26));
            strip.removeFromRight(4);
            bypassButton.setBounds(strip.removeFromRight(30));
            strip.removeFromRight(4);
            collapseButton.setBounds(strip.removeFromRight(26));
            strip.removeFromRight(6);
            moduleSelectButton.setBounds(strip.removeFromRight(88));
            slotTitleLabel.setBounds(strip);
            return;
        }

        auto rightRail = area.removeFromRight(RIGHT_RAIL_WIDTH).reduced(6, 6);
        collapseButton.setBounds(rightRail.removeFromTop(24));
        rightRail.removeFromTop(6);
        bypassButton.setBounds(rightRail.removeFromTop(24));
        removeButton.setBounds(rightRail.removeFromBottom(24));

        auto header = area.removeFromTop(HEADER_HEIGHT).reduced(6, 4);
        moduleSelectButton.setBounds(header.removeFromRight(96));
        slotTitleLabel.setBounds(header);

        auto body = area.reduced(10, 6);

        auto layoutKnob = [](juce::Rectangle<int> cell, juce::Slider &slider, juce::Label &label)
        {
            label.setBounds(cell.removeFromBottom(14));
            slider.setBounds(cell);
        };

        layoutKnob(body.removeFromRight(68), mixSlider, mixLabel);

        // Column Oscillator Grid
        if (currentType == ModuleType::Oscillator)
        {
            const int totalW = body.getWidth();
            auto col1 = body.removeFromLeft(juce::roundToInt(totalW * 0.26f)).reduced(4, 2);
            auto col2 = body.removeFromLeft(juce::roundToInt(totalW * 0.30f)).reduced(4, 2);
            visualizerBounds = body.reduced(6, 4);

            // column 1- Signal dropdown + Volume &amp; Mix knobs
            waveformComboBox.setBounds(col1.removeFromTop(26));
            col1.removeFromTop(8);
            auto col1Knobs = col1;
            layoutKnob(col1Knobs.removeFromLeft(col1Knobs.getWidth() / 2), volumeSlider, volumeLabel);
            layoutKnob(col1Knobs, mixSlider, mixLabel);

            // column 2- Top row = Octave, Semitone, Fine & Bottom rows = Unison, Detune, Blend, PW
            auto pitchRow = col2.removeFromTop(42);
            const int pitchW = pitchRow.getWidth() / 3;
            auto layoutBox = [](juce::Rectangle<int> cell, juce::Slider &s, juce::Label &l)
            {
                l.setBounds(cell.removeFromTop(14));
                s.setBounds(cell.reduced(2, 1));
            };
            layoutBox(pitchRow.removeFromLeft(pitchW), octaveSlider, octaveLabel);
            layoutBox(pitchRow.removeFromLeft(pitchW), semitoneSlider, semitoneLabel);
            layoutBox(pitchRow, fineTuneSlider, fineTuneLabel);

            col2.removeFromTop(6);
            auto unisonRow = col2;
            const int uniW = unisonRow.getWidth() / 4;
            layoutBox(unisonRow.removeFromLeft(uniW), unisonVoicesSlider, unisonVoicesLabel);
            layoutKnob(unisonRow.removeFromLeft(uniW), detuneSlider, detuneLabel);
            layoutKnob(unisonRow.removeFromLeft(uniW), unisonBlendSlider, unisonBlendLabel);
            layoutKnob(unisonRow, pulseWidthSlider, pulseWidthLabel);
        }

        else if (currentType == ModuleType::Filter)
        {
            auto left = body.removeFromLeft(130);
            filterTypeComboBox.setBounds(left.withSizeKeepingCentre(122, 26));

            const int knobWidth = body.getWidth() / 2;

            layoutKnob(body.removeFromLeft(knobWidth), cutoffSlider, cutoffLabel);
            layoutKnob(body, resonanceSlider, resonanceLabel);
        }

        else if (currentType == ModuleType::ADSR)
        {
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
}
