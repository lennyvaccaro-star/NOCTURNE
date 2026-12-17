#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include "Engine/Generator.h"

namespace nocturne
{
class PianoRollView : public juce::Component
{
public:
    void setPattern (std::shared_ptr<const Pattern> p) { pattern = std::move (p); repaint(); }
    void setPlayhead (double beat);
    void setVisibleParts (bool chords, bool bass, bool melody);
    void paint (juce::Graphics&) override;

private:
    std::shared_ptr<const Pattern> pattern;
    double playhead = -1.0;
    bool showChords = true, showBass = true, showMelody = true;
};
} // namespace nocturne
