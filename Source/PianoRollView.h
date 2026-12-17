#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <functional>
#include "Engine/Generator.h"

namespace nocturne
{
class PianoRollView : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setPattern (std::shared_ptr<const Pattern> p) { pattern = std::move (p); repaint(); }
    void setPlayhead (double beat);
    void setVisibleParts (bool chords, bool bass, bool melody);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

    // click on a chord name -> (slot index, area of the name on screen)
    std::function<void (int, juce::Rectangle<int>)> onChordClicked;

private:
    juce::Rectangle<float> nameArea (int slot) const;
    int slotAt (juce::Point<float> p) const;
    int hoverSlot = -1;
    std::shared_ptr<const Pattern> pattern;
    double playhead = -1.0;
    bool showChords = true, showBass = true, showMelody = true;
};
} // namespace nocturne
