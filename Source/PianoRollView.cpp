#include "PianoRollView.h"
#include "NocturneLookAndFeel.h"

namespace nocturne
{
void PianoRollView::setPlayhead (double beat)
{
    if (std::abs (beat - playhead) > 1.0e-4)
    {
        playhead = beat;
        repaint();
    }
}

void PianoRollView::setVisibleParts (bool c, bool b, bool m)
{
    if (c != showChords || b != showBass || m != showMelody)
    {
        showChords = c; showBass = b; showMelody = m;
        repaint();
    }
}

juce::Rectangle<float> PianoRollView::nameArea (int slot) const
{
    if (pattern == nullptr || slot < 0 || slot >= (int) pattern->chords.size()) return {};
    auto inner = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    auto strip = inner.removeFromTop (30.0f);
    inner.removeFromTop (6.0f);
    inner.removeFromLeft (28.0f);
    const float beatW = inner.getWidth() / (float) pattern->lengthBeats;
    const auto& c = pattern->chords[(size_t) slot];
    return { inner.getX() + (float) c.start * beatW + 2.0f, strip.getY(), (float) c.length * beatW - 4.0f, strip.getHeight() };
}

int PianoRollView::slotAt (juce::Point<float> p) const
{
    if (pattern == nullptr) return -1;
    for (int i = 0; i < (int) pattern->chords.size(); ++i)
        if (nameArea (i).contains (p)) return i;
    return -1;
}

void PianoRollView::mouseMove (const juce::MouseEvent& e)
{
    const int s = slotAt (e.position);
    if (s != hoverSlot) { hoverSlot = s; repaint(); }
    setMouseCursor (s >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void PianoRollView::mouseExit (const juce::MouseEvent&)
{
    if (hoverSlot >= 0) { hoverSlot = -1; repaint(); }
}

void PianoRollView::mouseDown (const juce::MouseEvent& e)
{
    const int s = slotAt (e.position);
    if (s >= 0 && onChordClicked)
        onChordClicked (s, localAreaToGlobal (nameArea (s).toNearestInt()));
}

void PianoRollView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (area, 14.0f);

    if (pattern == nullptr || pattern->chords.empty())
        return;

    const auto& p = *pattern;
    auto inner = area.reduced (14.0f, 10.0f);
    auto nameStrip = inner.removeFromTop (30.0f);
    inner.removeFromTop (6.0f);
    const float keyW = 28.0f;
    auto labels = inner.removeFromLeft (keyW);
    auto roll = inner;

    // pitch range
    int lo = 127, hi = 0;
    for (auto* list : { &p.chordNotes, &p.bassNotes, &p.melody })
        for (const auto& n : *list) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    if (lo > hi) { lo = 48; hi = 72; }
    lo -= 2; hi += 2;
    if (hi - lo < 30) { int extra = 30 - (hi - lo); lo -= extra / 2; hi += extra - extra / 2; }
    const int range = hi - lo + 1;
    const float rowH = roll.getHeight() / (float) range;
    const float beatW = roll.getWidth() / (float) p.lengthBeats;

    auto xOf = [&] (double beat) { return roll.getX() + (float) beat * beatW; };
    auto yOf = [&] (int pitch) { return roll.getBottom() - (float) (pitch - lo + 1) * rowH; };

    // black-key rows + octave lines
    for (int pitch = lo; pitch <= hi; ++pitch)
    {
        const int pc = pitch % 12;
        if (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10)
        {
            g.setColour (Colours::bg.withAlpha (0.35f));
            g.fillRect (roll.getX(), yOf (pitch), roll.getWidth(), rowH);
        }
        if (pc == 0)
        {
            g.setColour (Colours::line);
            g.drawHorizontalLine ((int) (yOf (pitch) + rowH), roll.getX(), roll.getRight());
            g.setColour (Colours::dim);
            g.setFont (uiFont (10.0f));
            g.drawText ("C" + juce::String (pitch / 12 - 1), labels.withY (yOf (pitch) - 4.0f).withHeight (rowH + 8.0f),
                        juce::Justification::centredLeft);
        }
    }

    // beat / bar grid
    for (int b = 0; b <= (int) p.lengthBeats; ++b)
    {
        const bool bar = (b % 4 == 0);
        g.setColour (bar ? Colours::line.brighter (0.35f) : Colours::line.withAlpha (0.6f));
        g.drawVerticalLine ((int) xOf (b), roll.getY(), roll.getBottom());
    }

    // chord names (clickable)
    for (int ci = 0; ci < (int) p.chords.size(); ++ci)
    {
        const auto& c = p.chords[(size_t) ci];
        auto r = juce::Rectangle<float> (xOf (c.start) + 2.0f, nameStrip.getY(), (float) c.length * beatW - 4.0f, nameStrip.getHeight());
        g.setColour (ci == hoverSlot ? Colours::panelHi.brighter (0.12f) : Colours::panelHi);
        g.fillRoundedRectangle (r, 8.0f);
        if (ci == hoverSlot)
        {
            g.setColour (Colours::lavender.withAlpha (0.7f));
            g.drawRoundedRectangle (r, 8.0f, 1.0f);
        }
        if (c.edited)
        {
            g.setColour (Colours::pink);
            g.fillEllipse (r.getX() + 8.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
        }
        g.setColour (showChords ? Colours::text : Colours::dim);
        float fs = 14.0f;
        while (fs > 9.0f && juce::GlyphArrangement::getStringWidth (uiFont (fs, true), c.name) > r.getWidth() - 8.0f) fs -= 0.5f;
        g.setFont (uiFont (fs, true));
        g.drawText (c.name, r, juce::Justification::centred);
    }

    auto drawNotes = [&] (const std::vector<NoteEvent>& notes, juce::Colour col, bool visible, float alpha)
    {
        const auto c = visible ? col.withAlpha (alpha) : Colours::dim.withAlpha (0.18f);
        for (const auto& n : notes)
        {
            auto r = juce::Rectangle<float> (xOf (n.start) + 0.5f, yOf (n.pitch) + 0.5f,
                                             juce::jmax (2.0f, (float) n.length * beatW - 1.0f), juce::jmax (2.0f, rowH - 1.0f));
            g.setColour (c.withMultipliedAlpha (0.55f + 0.45f * (float) n.velocity / 127.0f));
            g.fillRoundedRectangle (r, juce::jmin (3.0f, rowH * 0.4f));
        }
    };
    drawNotes (p.bassNotes, Colours::mint, showBass && showChords, 0.85f);
    drawNotes (p.chordNotes, Colours::lavender, showChords, 0.75f);
    drawNotes (p.melody, Colours::peach, showMelody, 1.0f);

    // playhead
    if (playhead >= 0.0)
    {
        g.setColour (Colours::pink);
        const float x = xOf (playhead);
        g.drawLine (x, nameStrip.getY(), x, roll.getBottom(), 1.5f);
    }
}
} // namespace nocturne
