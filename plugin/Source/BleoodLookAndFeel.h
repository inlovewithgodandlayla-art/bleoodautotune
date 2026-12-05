#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Red-on-black look.
class BleoodLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static juce::Colour red()  { return juce::Colour (0xffd0102e); }
    static juce::Colour dark() { return juce::Colour (0xff0a0a0a); }

    BleoodLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1a1a1a));
        setColour (juce::ComboBox::textColourId, juce::Colours::white);
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff5a0d18));
        setColour (juce::ComboBox::arrowColourId, red());
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff141414));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, red());
        setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, juce::Colours::white);
        setColour (juce::ToggleButton::textColourId, juce::Colours::white);
        setColour (juce::ToggleButton::tickColourId, red());
        setColour (juce::ToggleButton::tickDisabledColourId, juce::Colour (0xff5a0d18));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
        const float cx = bounds.getCentreX(), cy = bounds.getCentreY();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        g.setColour (juce::Colour (0xff181818));
        g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        juce::Path track;
        track.addCentredArc (cx, cy, radius - 3.0f, radius - 3.0f, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colour (0xff3a0a12));
        g.strokePath (track, juce::PathStrokeType (4.0f));

        juce::Path value;
        value.addCentredArc (cx, cy, radius - 3.0f, radius - 3.0f, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (red());
        g.strokePath (value, juce::PathStrokeType (4.0f));

        juce::Path pointer;
        pointer.addRectangle (-1.5f, -radius + 9.0f, 3.0f, radius * 0.42f);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (cx, cy));
    }
};
