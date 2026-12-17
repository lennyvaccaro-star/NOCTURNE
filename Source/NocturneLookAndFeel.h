#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace nocturne
{
namespace Colours
{
    const juce::Colour bg       { 0xff0a0a0c };
    const juce::Colour panel    { 0xff141418 };
    const juce::Colour panelHi  { 0xff1c1c22 };
    const juce::Colour line     { 0xff26262d };
    const juce::Colour text     { 0xfff2f2f4 };
    const juce::Colour dim      { 0xff85858f };
    const juce::Colour lavender { 0xffbcaaff };
    const juce::Colour peach    { 0xffffb89a };
    const juce::Colour mint     { 0xff9fe3c8 };
    const juce::Colour pink     { 0xffff9ec4 };
    const juce::Colour sky      { 0xffa8d4ff };
}

inline juce::Font uiFont (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

class NocturneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NocturneLookAndFeel()
    {
        using namespace juce;
        setColour (ResizableWindow::backgroundColourId, Colours::bg);
        setColour (ComboBox::backgroundColourId, Colours::panel);
        setColour (ComboBox::textColourId, Colours::text);
        setColour (ComboBox::outlineColourId, Colours::line);
        setColour (ComboBox::arrowColourId, Colours::dim);
        setColour (PopupMenu::backgroundColourId, Colours::panelHi);
        setColour (PopupMenu::textColourId, Colours::text);
        setColour (PopupMenu::highlightedBackgroundColourId, Colours::lavender.withAlpha (0.25f));
        setColour (PopupMenu::highlightedTextColourId, Colours::text);
        setColour (Label::textColourId, Colours::dim);
        setColour (TextButton::buttonColourId, Colours::panel);
        setColour (TextButton::textColourOffId, Colours::text);
        setColour (TextButton::textColourOnId, Colours::bg);
        setColour (Slider::textBoxTextColourId, Colours::text);
        setColour (TooltipWindow::backgroundColourId, Colours::panelHi);
        setColour (TooltipWindow::textColourId, Colours::text);
        setColour (TooltipWindow::outlineColourId, Colours::line);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override              { return uiFont (14.0f); }
    juce::Font getPopupMenuFont() override                             { return uiFont (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override     { return uiFont (12.5f, true); }
    juce::Font getLabelFont (juce::Label& l) override                  { return l.getFont(); }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
        g.setColour (box.isMouseOver (true) ? Colours::panelHi : Colours::panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (Colours::line);
        g.drawRoundedRectangle (r, 10.0f, 1.0f);

        juce::Path chevron;
        const float cx = (float) width - 16.0f, cy = (float) height * 0.5f;
        chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
        chevron.lineTo (cx, cy + 2.0f);
        chevron.lineTo (cx + 4.0f, cy - 2.0f);
        g.setColour (Colours::dim);
        g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (12, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setColour (juce::Label::textColourId, Colours::text);
    }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (Colours::panelHi);
        g.setColour (Colours::line);
        g.drawRect (0, 0, w, h);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (Colours::line);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
        g.setColour (accent);
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto dot = centre.getPointOnCircumference (radius, angle);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (dot));

        g.setColour (Colours::text);
        g.setFont (uiFont (13.0f, true));
        g.drawText (s.getTextFromValue (s.getValue()), bounds, juce::Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const float rad = r.getHeight() * 0.5f;
        const bool primary = (bool) b.getProperties().getWithDefault ("primary", false);
        const auto accent = b.findColour (juce::TextButton::buttonOnColourId);

        if (b.getToggleState() || primary)
        {
            g.setColour (accent.withMultipliedBrightness (down ? 0.85f : (over ? 1.08f : 1.0f)));
            g.fillRoundedRectangle (r, rad);
        }
        else
        {
            g.setColour (over ? Colours::panelHi : Colours::panel);
            g.fillRoundedRectangle (r, rad);
            g.setColour (down ? accent : Colours::line);
            g.drawRoundedRectangle (r, rad, 1.0f);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool primary = (bool) b.getProperties().getWithDefault ("primary", false);
        g.setColour ((b.getToggleState() || primary) ? Colours::bg : Colours::text);
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};
} // namespace nocturne
