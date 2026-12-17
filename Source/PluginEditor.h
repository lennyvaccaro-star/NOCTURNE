#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "PianoRollView.h"
#include "NocturneLookAndFeel.h"

namespace nocturne
{
// A tile you drag straight into FL Studio (or any DAW / Finder) as a .mid file
class DragTile : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragTile (const juce::String& title, juce::Colour accent, int parts);
    std::function<juce::File (int parts)> makeFile;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { dragStarted = false; }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::String title;
    juce::Colour accent;
    int parts;
    bool dragStarted = false;
};
} // namespace nocturne

class NocturneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NocturneEditor (NocturneProcessor&);
    ~NocturneEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshFromPattern();
    juce::File exportFile (int parts);

    NocturneProcessor& proc;
    nocturne::NocturneLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    using APVTS = juce::AudioProcessorValueTreeState;

    struct LabeledCombo
    {
        juce::Label label;
        juce::ComboBox box;
        std::unique_ptr<APVTS::ComboBoxAttachment> att;
    };
    struct Knob
    {
        juce::Label label;
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<APVTS::SliderAttachment> att;
    };

    LabeledCombo keyBox, scaleBox, styleBox, barsBox, rateBox, rhythmBox, melodyBox;
    void showChordMenu (int slot, juce::Rectangle<int> screenArea);
    Knob complexity, density, swing, humanize, octave, volume;

    nocturne::PianoRollView roll;

    juce::TextButton playButton { "PLAY" }, soundButton { "SOUND" };
    juce::TextButton newChordsButton { "NEW CHORDS" }, newMelodyButton { "NEW MELODY" },
                     newAllButton { "NEW ALL" }, undoButton { "UNDO" };
    juce::TextButton outChordsButton { "CHORDS" }, outMelodyButton { "MELODY" }, outBassButton { "BASS" };
    std::unique_ptr<APVTS::ButtonAttachment> soundAtt, outChordsAtt, outMelodyAtt, outBassAtt;

    nocturne::DragTile dragChords { "CHORDS", nocturne::Colours::lavender, 1 | 2 },
                       dragMelody { "MELODY", nocturne::Colours::peach, 4 },
                       dragAll    { "ALL", nocturne::Colours::pink, 7 };
    juce::TextButton saveButton { "SAVE .MID" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Label keyInfo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NocturneEditor)
};
