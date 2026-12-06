#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace rs::theme
{
    const juce::Colour background   { 0xff141417 };
    const juce::Colour panel        { 0xff1d1e23 };
    const juce::Colour panelLight   { 0xff26272d };
    const juce::Colour edge         { 0xff2f3037 };
    const juce::Colour text         { 0xffe8e6e1 };
    const juce::Colour textDim      { 0xff8a8a90 };
    const juce::Colour accent       { 0xffe07a2f };
    const juce::Colour good         { 0xff7fb069 };
    const juce::Colour warn         { 0xffd9534f };

    /** Couleurs sombres pour tous les composants JUCE de l'appli. */
    class LookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColourScheme ({ background, panel, panelLight, edge, text, accent,
                               juce::Colours::black, accent, text });
            setColour (juce::TextEditor::backgroundColourId, panelLight);
            setColour (juce::TextEditor::outlineColourId, edge);
            setColour (juce::TextEditor::focusedOutlineColourId, accent);
            setColour (juce::ComboBox::backgroundColourId, panelLight);
            setColour (juce::ComboBox::outlineColourId, edge);
            setColour (juce::TextButton::buttonColourId, panelLight);
            setColour (juce::TextButton::buttonOnColourId, accent);
            setColour (juce::TextButton::textColourOnId, juce::Colours::black);
            setColour (juce::ListBox::backgroundColourId, panel);
            setColour (juce::TableHeaderComponent::backgroundColourId, panelLight);
            setColour (juce::TableHeaderComponent::textColourId, textDim);
            setColour (juce::TableHeaderComponent::outlineColourId, edge);
            setColour (juce::TabbedButtonBar::tabTextColourId, textDim);
            setColour (juce::TabbedButtonBar::frontTextColourId, text);
            setColour (juce::TabbedComponent::backgroundColourId, background);
            setColour (juce::TabbedComponent::outlineColourId, edge);
            setColour (juce::Slider::thumbColourId, text);
            setColour (juce::Slider::trackColourId, accent);
            setColour (juce::Slider::backgroundColourId, panelLight);
            setColour (juce::Label::textColourId, text);
            setColour (juce::ToggleButton::tickColourId, accent);
            setColour (juce::HyperlinkButton::textColourId, accent);
            setColour (juce::ScrollBar::thumbColourId, edge.brighter (0.3f));
            setColour (juce::PopupMenu::backgroundColourId, panelLight);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
        }
    };
}
