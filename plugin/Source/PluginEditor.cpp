#include "PluginEditor.h"

namespace
{
    juce::String noteName (int midi)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int pc = ((midi % 12) + 12) % 12;
        return juce::String (names[pc]) + juce::String (midi / 12 - 1);
    }
}

BleoodTuneEditor::BleoodTuneEditor (BleoodTuneProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&laf);

    namespace sp = bleood::spec;
    setupKnob (knobs[0], sp::kRetune);
    setupKnob (knobs[1], sp::kStrength);
    setupKnob (knobs[2], sp::kHumanize);
    setupKnob (knobs[3], sp::kFlex);
    setupKnob (knobs[4], sp::kGlide);
    setupKnob (knobs[5], sp::kTuneRef);
    setupKnob (knobs[6], sp::kMix);
    setupKnob (knobs[7], sp::kGate);

    keyLabel.setText ("KEY", juce::dontSendNotification);
    scaleLabel.setText ("SCALE", juce::dontSendNotification);
    addAndMakeVisible (keyLabel);
    addAndMakeVisible (scaleLabel);

    for (int i = 0; i < 12; ++i) keyBox.addItem (sp::kKeyNames[i], i + 1);
    for (int i = 0; i < 6; ++i)  scaleBox.addItem (sp::kScaleNames[i], i + 1);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);
    keyAttachment   = std::make_unique<ComboAttachment> (processor.apvts, sp::kKeyId, keyBox);
    scaleAttachment = std::make_unique<ComboAttachment> (processor.apvts, sp::kScaleId, scaleBox);

    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<ButtonAttachment> (processor.apvts, sp::kBypassId, bypassButton);

    setSize (780, 420);
    startTimerHz (30);
}

BleoodTuneEditor::~BleoodTuneEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BleoodTuneEditor::setupKnob (Knob& k, const bleood::FloatSpec& spec)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 86, 18);
    k.label.setText (spec.name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<SliderAttachment> (processor.apvts, spec.id, k.slider);
}

void BleoodTuneEditor::paint (juce::Graphics& g)
{
    g.fillAll (BleoodLookAndFeel::dark());

    g.setColour (BleoodLookAndFeel::red());
    g.setFont (juce::Font (34.0f, juce::Font::bold));
    g.drawText ("BLEOODTUNE", 20, 10, 400, 44, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff7a7a7a));
    g.setFont (juce::Font (12.0f));
    g.drawText ("signature autotune", 22, 48, 300, 16, juce::Justification::centredLeft);

    // pitch read-out
    g.setColour (juce::Colour (0xff141414));
    g.fillRoundedRectangle (meterArea.toFloat(), 8.0f);
    g.setColour (juce::Colour (0xff3a0a12));
    g.drawRoundedRectangle (meterArea.toFloat(), 8.0f, 1.0f);

    auto inner = meterArea.reduced (14, 8);
    g.setColour (shownVoiced ? juce::Colours::white : juce::Colour (0xff5a5a5a));
    g.setFont (juce::Font (38.0f, juce::Font::bold));
    g.drawText (shownVoiced ? noteName (shownNote) : juce::String ("--"), inner.removeFromLeft (150), juce::Justification::centredLeft);

    g.setFont (juce::Font (14.0f));
    g.setColour (juce::Colour (0xffb0b0b0));
    g.drawText (shownVoiced ? juce::String (shownCents, 0) + " cents correction" : juce::String ("no voice detected"),
                inner.removeFromTop (22), juce::Justification::centredLeft);

    // correction bar (centre = no correction, +/-100 cents at the ends)
    auto bar = inner.removeFromTop (16).withTrimmedTop (4).toFloat();
    g.setColour (juce::Colour (0xff262626));
    g.fillRoundedRectangle (bar, 4.0f);
    if (shownVoiced)
    {
        const float clamped = juce::jlimit (-100.0f, 100.0f, shownCents);
        const float cx = bar.getCentreX();
        const float x2 = cx + (clamped / 100.0f) * (bar.getWidth() * 0.5f);
        g.setColour (BleoodLookAndFeel::red());
        g.fillRect (juce::Rectangle<float> (juce::jmin (cx, x2), bar.getY(), std::abs (x2 - cx) + 1.0f, bar.getHeight()));
    }
    g.setColour (juce::Colours::white);
    g.fillRect (bar.getCentreX() - 1.0f, bar.getY() - 2.0f, 2.0f, bar.getHeight() + 4.0f);
}

void BleoodTuneEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (54);

    auto row = area.removeFromTop (30);
    keyLabel.setBounds (row.removeFromLeft (40));
    keyBox.setBounds (row.removeFromLeft (90));
    row.removeFromLeft (16);
    scaleLabel.setBounds (row.removeFromLeft (56));
    scaleBox.setBounds (row.removeFromLeft (170));
    bypassButton.setBounds (row.removeFromRight (110));

    area.removeFromTop (12);
    meterArea = area.removeFromTop (100);
    area.removeFromTop (14);

    const int w = area.getWidth() / 8;
    for (int i = 0; i < 8; ++i)
    {
        auto cell = area.removeFromLeft (w);
        knobs[i].label.setBounds (cell.removeFromTop (20));
        knobs[i].slider.setBounds (cell);
    }
}

void BleoodTuneEditor::timerCallback()
{
    const bool v = processor.uiVoiced.load();
    const int  n = processor.uiTargetNote.load();
    const float c = processor.uiCents.load();
    if (v != shownVoiced || n != shownNote || std::abs (c - shownCents) > 0.5f)
    {
        shownVoiced = v; shownNote = n; shownCents = c;
        repaint (meterArea);
    }
}
