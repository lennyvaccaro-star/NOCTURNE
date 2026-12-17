#include "PluginEditor.h"
#include "MidiExport.h"

using namespace nocturne;

//==============================================================================
DragTile::DragTile (const juce::String& t, juce::Colour a, int p) : title (t), accent (a), parts (p)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag into FL Studio (playlist or piano roll)");
}

void DragTile::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isMouseOver() ? Colours::panelHi : Colours::panel);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (isMouseOver() ? accent : Colours::line);
    g.drawRoundedRectangle (r, 12.0f, 1.0f);

    g.setColour (accent);
    g.fillEllipse (r.getX() + 12.0f, r.getY() + 12.0f, 8.0f, 8.0f);

    // little "drag down" arrow
    const float ax = r.getRight() - 16.0f, ay = r.getY() + 12.0f;
    juce::Path arrow;
    arrow.startNewSubPath (ax, ay);
    arrow.lineTo (ax, ay + 9.0f);
    arrow.startNewSubPath (ax - 3.5f, ay + 5.5f);
    arrow.lineTo (ax, ay + 9.0f);
    arrow.lineTo (ax + 3.5f, ay + 5.5f);
    g.setColour (Colours::dim);
    g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (Colours::text);
    g.setFont (uiFont (12.5f, true));
    g.drawText (title, r.withTrimmedTop (r.getHeight() * 0.45f).withTrimmedLeft (12.0f), juce::Justification::centredLeft);
}

void DragTile::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 5 || makeFile == nullptr)
        return;
    dragStarted = true;
    auto f = makeFile (parts);
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//==============================================================================
NocturneEditor::NocturneEditor (NocturneProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);

    auto setupCombo = [this] (LabeledCombo& c, const juce::String& paramId, const juce::String& title)
    {
        c.label.setText (title, juce::dontSendNotification);
        c.label.setFont (uiFont (10.5f, true));
        c.label.setColour (juce::Label::textColourId, Colours::dim);
        addAndMakeVisible (c.label);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
            c.box.addItemList (choice->choices, 1);
        addAndMakeVisible (c.box);
        c.att = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, paramId, c.box);
    };
    setupCombo (keyBox, "key", "KEY");
    setupCombo (scaleBox, "scale", "SCALE");
    setupCombo (styleBox, "style", "STYLE");
    setupCombo (barsBox, "bars", "BARS");
    setupCombo (rateBox, "rate", "CHORDS / BAR");
    setupCombo (rhythmBox, "rhythm", "RHYTHM");
    setupCombo (melodyBox, "melodyMode", "MELODY");
    melodyBox.box.setTooltip ("Topline = singable line, Lead = synth / keys hook, Riff = looping arp");

    auto setupKnob = [this] (Knob& k, const juce::String& paramId, const juce::String& title, juce::Colour accent)
    {
        k.label.setText (title, juce::dontSendNotification);
        k.label.setFont (uiFont (10.5f, true));
        k.label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.label);
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        addAndMakeVisible (k.slider);
        k.att = std::make_unique<APVTS::SliderAttachment> (proc.apvts, paramId, k.slider);
    };
    setupKnob (complexity, "complexity", "COMPLEXITY", Colours::lavender);
    setupKnob (density, "density", "DENSITY", Colours::peach);
    setupKnob (swing, "swing", "SWING", Colours::mint);
    setupKnob (humanize, "humanize", "HUMANIZE", Colours::sky);
    setupKnob (octave, "octave", "MELODY OCT.", Colours::pink);
    setupKnob (volume, "previewVol", "VOL", Colours::dim);
    volume.label.setVisible (false);
    volume.slider.setTooltip ("Preview volume");

    complexity.slider.setTooltip ("Extensions (9, 11, 13) and substitutions (ii-V, tritone, borrowed chords)");
    density.slider.setTooltip ("How many notes the melody plays");
    swing.slider.setTooltip ("16th-note swing");
    humanize.slider.setTooltip ("Timing, velocity and chord roll");

    addAndMakeVisible (roll);
    roll.setTooltip ("Click a chord name to swap it (optional)");
    roll.onChordClicked = [this] (int slot, juce::Rectangle<int> area) { showChordMenu (slot, area); };

    // header
    playButton.setColour (juce::TextButton::buttonOnColourId, Colours::pink);
    playButton.setTooltip ("Audition the pattern (works even when FL Studio is stopped)");
    playButton.onClick = [this] { proc.setPreviewPlaying (! proc.isPreviewPlaying()); };
    addAndMakeVisible (playButton);

    soundButton.setClickingTogglesState (true);
    soundButton.setColour (juce::TextButton::buttonOnColourId, Colours::text);
    soundButton.setTooltip ("Built-in preview piano on/off (the MIDI output is not affected)");
    addAndMakeVisible (soundButton);
    soundAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "preview", soundButton);

    keyInfo.setFont (uiFont (12.0f));
    keyInfo.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (keyInfo);

    // actions
    newAllButton.getProperties().set ("primary", true);
    newAllButton.setColour (juce::TextButton::buttonOnColourId, Colours::lavender);
    newAllButton.onClick = [this] { proc.newAll(); };
    newChordsButton.setColour (juce::TextButton::buttonOnColourId, Colours::lavender);
    newChordsButton.onClick = [this] { proc.newChords(); };
    newMelodyButton.setColour (juce::TextButton::buttonOnColourId, Colours::peach);
    newMelodyButton.onClick = [this] { proc.newMelody(); };
    undoButton.setColour (juce::TextButton::buttonOnColourId, Colours::dim);
    undoButton.onClick = [this] { proc.undo(); };
    for (auto* b : { &newAllButton, &newChordsButton, &newMelodyButton, &undoButton })
        addAndMakeVisible (b);

    // MIDI out toggles
    auto setupToggle = [this] (juce::TextButton& b, const juce::String& paramId, juce::Colour c,
                               std::unique_ptr<APVTS::ButtonAttachment>& att, const juce::String& tip)
    {
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonOnColourId, c);
        b.setTooltip (tip);
        addAndMakeVisible (b);
        att = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, paramId, b);
    };
    setupToggle (outChordsButton, "outChords", Colours::lavender, outChordsAtt, "Send chords on MIDI channel 1");
    setupToggle (outMelodyButton, "outMelody", Colours::peach, outMelodyAtt, "Send melody on MIDI channel 2");
    setupToggle (outBassButton, "outBass", Colours::mint, outBassAtt, "Bass line on MIDI channel 3 (off = chords keep their root)");

    // drag & drop
    for (auto* t : { &dragChords, &dragMelody, &dragAll })
    {
        t->makeFile = [this] (int parts) { return exportFile (parts); };
        addAndMakeVisible (t);
    }

    saveButton.setColour (juce::TextButton::buttonOnColourId, Colours::text);
    saveButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        if (! pat) return;
        auto name = exportFileName (*pat, PartAll, proc.currentSettings().style, proc.getBpm());
        chooser = std::make_unique<juce::FileChooser> ("Save MIDI",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (name), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, pat] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  writeMidiFile (*pat, PartAll, proc.getBpm(), f.withFileExtension (".mid"));
                              });
    };
    addAndMakeVisible (saveButton);

    proc.onPatternChanged = [this] { refreshFromPattern(); };
    refreshFromPattern();

    setSize (1000, 660);
    startTimerHz (30);
}

NocturneEditor::~NocturneEditor()
{
    proc.onPatternChanged = nullptr;
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::File NocturneEditor::exportFile (int parts)
{
    auto pat = proc.getPattern();
    if (! pat) return {};
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("NOCTURNE");
    dir.createDirectory();
    auto f = dir.getChildFile (exportFileName (*pat, parts, proc.currentSettings().style, proc.getBpm()));
    return writeMidiFile (*pat, parts, proc.getBpm(), f);
}

void NocturneEditor::showChordMenu (int slot, juce::Rectangle<int> screenArea)
{
    auto pat = proc.getPattern();
    if (! pat || slot < 0 || slot >= (int) pat->chords.size()) return;
    const auto settings = proc.currentSettings();
    const auto opts = chordOptions (settings, *pat, slot);
    const auto& current = pat->chords[(size_t) slot];
    const double start = current.start;
    const int resetId = 100000;

    // build "Group|Sub" -> nested menus, keeping the order
    struct Sub { juce::String name; juce::PopupMenu menu; };
    struct Top { juce::String name; juce::PopupMenu items; std::vector<Sub> subs; };
    std::vector<Top> tops;
    auto findTop = [&tops] (const juce::String& n) -> Top& {
        for (auto& t : tops) if (t.name == n) return t;
        tops.push_back ({ n, {}, {} });
        return tops.back();
    };

    for (int i = 0; i < (int) opts.size(); ++i)
    {
        const auto group = juce::String::fromUTF8 (opts[(size_t) i].group.c_str());
        const auto label = juce::String::fromUTF8 (opts[(size_t) i].label.c_str());
        const bool tick = label == juce::String::fromUTF8 (current.name.c_str());
        auto& top = findTop (group.upToFirstOccurrenceOf ("|", false, false));
        if (group.contains ("|"))
        {
            const auto subName = group.fromFirstOccurrenceOf ("|", false, false);
            Sub* sub = nullptr;
            for (auto& sb : top.subs) if (sb.name == subName) sub = &sb;
            if (sub == nullptr) { top.subs.push_back ({ subName, {} }); sub = &top.subs.back(); }
            sub->menu.addItem (i + 1, label, true, tick);
        }
        else
            top.items.addItem (i + 1, label, true, tick);
    }

    juce::PopupMenu menu;
    menu.addSectionHeader ("Swap " + juce::String::fromUTF8 (current.name.c_str()));
    for (auto& t : tops)
    {
        juce::PopupMenu m = t.items;
        for (auto& sb : t.subs) m.addSubMenu (sb.name, sb.menu);
        menu.addSubMenu (t.name, m);
    }
    if (current.edited)
    {
        menu.addSeparator();
        menu.addItem (resetId, "Back to the generated chord");
    }

    juce::Component::SafePointer<NocturneEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (screenArea).withMinimumWidth (220),
                        [safe, opts, start, resetId] (int result)
                        {
                            if (safe == nullptr || result == 0) return;
                            if (result == resetId) safe->proc.resetChordOverride (start);
                            else if (result > 0 && result <= (int) opts.size()) safe->proc.setChordOverride (opts[(size_t) result - 1].ov);
                        });
}

void NocturneEditor::refreshFromPattern()
{
    roll.setPattern (proc.getPattern());
    undoButton.setEnabled (proc.canUndo());
    undoButton.setAlpha (proc.canUndo() ? 1.0f : 0.4f);
}

void NocturneEditor::timerCallback()
{
    roll.setPlayhead (proc.getPlayheadBeat());
    roll.setVisibleParts (outChordsButton.getToggleState(), outBassButton.getToggleState(), outMelodyButton.getToggleState());

    const bool previewing = proc.isPreviewPlaying();
    playButton.setButtonText (previewing ? "STOP" : "PLAY");
    playButton.setToggleState (previewing, juce::dontSendNotification);

    if (auto pat = proc.getPattern())
        keyInfo.setText (juce::String (pat->keyName) + "   ·   " + juce::String (juce::roundToInt (proc.getBpm())) + " BPM",
                         juce::dontSendNotification);
}

//==============================================================================
void NocturneEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::bg);

    g.setColour (Colours::text);
    g.setFont (juce::Font (juce::FontOptions (28.0f, juce::Font::bold)).withExtraKerningFactor (0.28f));
    g.drawText ("NOCTURNE", 28, 18, 300, 32, juce::Justification::centredLeft);

    g.setColour (Colours::dim);
    g.setFont (uiFont (10.5f).withExtraKerningFactor (0.2f));
    g.drawText ("MIDI CHORDS & MELODIES  -  BY LE2NY", 30, 48, 400, 14, juce::Justification::centredLeft);

    // section captions
    g.setFont (uiFont (10.5f, true));
    g.drawText ("MIDI OUT", 700, 462, 200, 14, juce::Justification::centredLeft);
    g.drawText ("DRAG TO FL STUDIO", 700, 526, 200, 14, juce::Justification::centredLeft);

    g.setColour (Colours::line);
    g.drawHorizontalLine (446, 28.0f, 972.0f);

    g.setColour (Colours::dim.withAlpha (0.6f));
    g.setFont (uiFont (9.5f));
    g.drawText ("VELOURS", getWidth() - 128, getHeight() - 22, 100, 14, juce::Justification::centredRight);
}

void NocturneEditor::resized()
{
    // header
    volume.slider.setBounds (920, 14, 50, 50);
    soundButton.setBounds (832, 24, 80, 32);
    playButton.setBounds (744, 24, 80, 32);
    keyInfo.setBounds (480, 24, 254, 32);

    // selectors
    struct Col { LabeledCombo* c; int w; };
    const Col cols[] = { { &keyBox, 90 }, { &scaleBox, 150 }, { &styleBox, 170 }, { &barsBox, 76 },
                         { &rateBox, 116 }, { &rhythmBox, 116 }, { &melodyBox, 130 } };
    int x = 28;
    for (auto& c : cols)
    {
        c.c->label.setBounds (x + 2, 80, c.w, 16);
        c.c->box.setBounds (x, 98, c.w, 36);
        x += c.w + 12;
    }

    roll.setBounds (28, 148, 944, 284);

    // knobs
    Knob* knobs[] = { &complexity, &density, &swing, &humanize, &octave };
    for (int i = 0; i < 5; ++i)
    {
        knobs[i]->slider.setBounds (28 + i * 88, 466, 80, 80);
        knobs[i]->label.setBounds (28 + i * 88 - 4, 548, 88, 16);
    }

    // actions
    newAllButton.setBounds (480, 470, 196, 38);
    newChordsButton.setBounds (480, 516, 94, 32);
    newMelodyButton.setBounds (582, 516, 94, 32);
    undoButton.setBounds (480, 556, 196, 30);

    // MIDI out + drag tiles
    outChordsButton.setBounds (700, 480, 86, 30);
    outMelodyButton.setBounds (793, 480, 86, 30);
    outBassButton.setBounds (886, 480, 86, 30);

    dragChords.setBounds (700, 544, 86, 54);
    dragMelody.setBounds (793, 544, 86, 54);
    dragAll.setBounds (886, 544, 86, 54);
    saveButton.setBounds (700, 606, 272, 28);
}
