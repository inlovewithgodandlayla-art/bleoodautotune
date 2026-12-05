#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "BleoodLookAndFeel.h"

class BleoodTuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BleoodTuneEditor (BleoodTuneProcessor&);
    ~BleoodTuneEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment    = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;   // declared last: destroyed before the slider
    };

    void setupKnob (Knob& k, const bleood::FloatSpec& spec);

    BleoodTuneProcessor& processor;
    BleoodLookAndFeel laf;

    Knob knobs[8];

    juce::Label keyLabel, scaleLabel;
    juce::ComboBox keyBox, scaleBox;
    juce::ToggleButton bypassButton { "BYPASS" };
    std::unique_ptr<ComboAttachment> keyAttachment, scaleAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;

    bool shownVoiced = false;
    int shownNote = 69;
    float shownCents = 0.0f;
    juce::Rectangle<int> meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BleoodTuneEditor)
};
