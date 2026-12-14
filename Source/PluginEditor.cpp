/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace spandan
{

    SpandanAudioProcessorEditor::SpandanAudioProcessorEditor(SpandanAudioProcessor &p)
        : AudioProcessorEditor(&p),
          audioProcessor(p),
          oscilloscopeComponent(p.audioFifo),
          keyboardComponent(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)

    {

        setLookAndFeel(&cyberJungleLookAndFeel);
        setSize(920, 640);

        addAndMakeVisible(keyboardComponent);
        addAndMakeVisible(oscilloscopeComponent);
        addAndMakeVisible(modularRackComponent);
    }

    SpandanAudioProcessorEditor::~SpandanAudioProcessorEditor()
    {
        setLookAndFeel(nullptr);
    }

    //==============================================================================
    void SpandanAudioProcessorEditor::drawCyberJungleArt(juce::Graphics &g)
    {
        const auto w = static_cast<float>(getWidth());

        juce::Path borderVine;
        borderVine.startNewSubPath(0.0f, 15.0f);
        borderVine.cubicTo(60.0f, 35.0f, 140.0f, 5.0f, 220.0f, 20.0f);
        borderVine.cubicTo(300.0f, 35.0f, w - 180.0f, 5.0f, w, 22.0f);
        g.setColour(juce::Colour(0x1f2e8b57));
        g.strokePath(borderVine, juce::PathStrokeType(3.0f));

        juce::Path cornerFernTopLeft;
        cornerFernTopLeft.startNewSubPath(0.0f, 0.0f);
        cornerFernTopLeft.quadraticTo(45.0f, 15.0f, 70.0f, 55.0f);
        cornerFernTopLeft.quadraticTo(25.0f, 40.0f, 0.0f, 65.0f);
        cornerFernTopLeft.closeSubPath();
        g.setColour(juce::Colour(0x142e8b57));
        g.fillPath(cornerFernTopLeft);

        juce::Path cornerFernTopRight;
        cornerFernTopRight.startNewSubPath(w, 0.0f);
        cornerFernTopRight.quadraticTo(w - 45.0f, 15.0f, w - 70.0f, 55.0f);
        cornerFernTopRight.quadraticTo(w - 25.0f, 40.0f, w, 65.0f);
        cornerFernTopRight.closeSubPath();
        g.fillPath(cornerFernTopRight);

        g.setColour(juce::Colour(0x1ab8860b));
        g.fillEllipse(8.0f, 8.0f, 18.0f, 18.0f);
        g.fillEllipse(w - 26.0f, 8.0f, 18.0f, 18.0f);
    }

    //==============================================================================
    void SpandanAudioProcessorEditor::drawCyberPanel(juce::Graphics &g, juce::Rectangle<int> bounds, const juce::String &title)
    {

        auto fBounds = bounds.toFloat();

        g.setColour(juce::Colour(0xeeffffff));
        g.fillRoundedRectangle(fBounds, 6.0f);

        g.setColour(juce::Colour(0xff2e8b57));
        g.drawRoundedRectangle(fBounds, 6.0f, 1.5f);

        juce::Path headerBar;
        headerBar.addRoundedRectangle(fBounds.getX(), fBounds.getY(), fBounds.getWidth(), 24.0f, 6.0f, 6.0f, false, false, false, false);
        g.setColour(juce::Colour(0x142e8b57));
        g.fillPath(headerBar);

        g.setColour(juce::Colour(0xffb8860b));
        g.drawHorizontalLine(bounds.getY() + 24, static_cast<float>(bounds.getX()), static_cast<float>(bounds.getRight()));

        g.setColour(juce::Colour(0xff1e5631));
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawText(title, bounds.getX() + 10, bounds.getY() + 3, bounds.getWidth() - 20, 18, juce::Justification::left);
    }

    //==============================================================================
    void SpandanAudioProcessorEditor::paint(juce::Graphics &g)
    {
        g.fillAll(juce::Colour(0xfff0fdf4));

        drawCyberJungleArt(g);

        const juce::String appTitle = juce::CharPointer_UTF8("SPANDAN (\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xAA\xE0\xA4\x82\xE0\xA4\xA6\xE0\xA4\xA8)");

        g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
        g.setColour(juce::Colour(0x402e8b57));
        g.drawText(appTitle, 0, 10, getWidth(), 28, juce::Justification::centred);
        g.setColour(juce::Colour(0xff1e5631));
        g.drawText(appTitle, 0, 8, getWidth(), 28, juce::Justification::centred);

        drawCyberPanel(g, juce::Rectangle<int>(600, 50, 305, 195), "LIVE OUTPUT MONITOR");
    }

    void SpandanAudioProcessorEditor::resized()
    {
        auto area = getLocalBounds();

        // Reserve top header
        area.removeFromTop(50);

        // Bottom MIDI keyboard strip
        auto keyboardArea = area.removeFromBottom(85).reduced(15, 5);
        keyboardComponent.setBounds(keyboardArea);

        // Middle workspace
        auto workspace = area.reduced(15, 0);
        workspace.removeFromBottom(10);

        // Left/main: Scrollable Modular Rack
        modularRackComponent.setBounds(workspace.removeFromLeft(570));

        // Gap between rack and oscilloscope
        workspace.removeFromLeft(15);

        // Right: Oscilloscope
        auto rightColumn = workspace;
        auto scopePanel = rightColumn.removeFromTop(195);

        scopePanel.removeFromTop(26); // panel header
        oscilloscopeComponent.setBounds(scopePanel.reduced(6));
    }
}
