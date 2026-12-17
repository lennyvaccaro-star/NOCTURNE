#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace nocturne;

namespace ID
{
    static const juce::String key = "key", scale = "scale", style = "style", bars = "bars", rate = "rate",
                              rhythm = "rhythm", complexity = "complexity", density = "density", swing = "swing",
                              humanize = "humanize", octave = "octave", melodyMode = "melodyMode", outChords = "outChords", outBass = "outBass",
                              outMelody = "outMelody", preview = "preview", previewVol = "previewVol";
}

static const int kChannelChords = 1, kChannelMelody = 2, kChannelBass = 1; // bass travels with the chords

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NocturneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    StringArray keys { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
    StringArray scales, styles, rates, rhythms;
    for (int i = 0; i < NumScales; ++i)       scales.add (scaleName (i));
    for (int i = 0; i < NumStyles; ++i)       styles.add (styleName (i));
    for (int i = 0; i < NumChordRates; ++i)   rates.add (chordRateName (i));
    for (int i = 0; i < NumChordRhythms; ++i) rhythms.add (chordRhythmName (i));
    StringArray melodyModes;
    for (int i = 0; i < NumMelodyModes; ++i)  melodyModes.add (melodyModeName (i));

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + "%"; });

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::key, 1 }, "Key", keys, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::scale, 1 }, "Scale", scales, (int) Minor));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::style, 1 }, "Style", styles, (int) LateNightRnB));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::bars, 1 }, "Bars", StringArray { "2", "4", "8" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::rate, 1 }, "Chords per bar", rates, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::rhythm, 1 }, "Rhythm", rhythms, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::complexity, 1 }, "Complexity", NormalisableRange<float> (0, 1), 0.5f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::density, 1 }, "Density", NormalisableRange<float> (0, 1), 0.5f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::swing, 1 }, "Swing", NormalisableRange<float> (0, 1), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::humanize, 1 }, "Humanize", NormalisableRange<float> (0, 1), 0.3f, pct));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { ID::octave, 1 }, "Melody octave", 3, 6, 5));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ID::melodyMode, 1 }, "Melody", melodyModes, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ID::outChords, 1 }, "Out chords", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ID::outBass, 1 }, "Bass", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ID::outMelody, 1 }, "Out melody", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ID::preview, 1 }, "Preview sound", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ID::previewVol, 1 }, "Preview volume", NormalisableRange<float> (0, 1), 0.7f, pct));
    return l;
}

NocturneProcessor::NocturneProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NOCTURNE", createLayout())
{
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            if (wp->paramID != ID::preview && wp->paramID != ID::previewVol
                && wp->paramID != ID::outChords && wp->paramID != ID::outMelody)
                apvts.addParameterListener (wp->paramID, this);

    pOutChords  = apvts.getRawParameterValue (ID::outChords);
    pOutBass    = apvts.getRawParameterValue (ID::outBass);
    pOutMelody  = apvts.getRawParameterValue (ID::outMelody);
    pPreview    = apvts.getRawParameterValue (ID::preview);
    pPreviewVol = apvts.getRawParameterValue (ID::previewVol);

    for (int i = 0; i < 16; ++i) synth.addVoice (new PreviewVoice());
    synth.addSound (new PreviewSound());

    chordSeed = randomSeed();
    melodySeed = randomSeed();
    humanizeSeed.store (randomSeed());
    regenerate();
}

NocturneProcessor::~NocturneProcessor()
{
    cancelPendingUpdate();
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            apvts.removeParameterListener (wp->paramID, this);
}

uint32_t NocturneProcessor::randomSeed()
{
    return (uint32_t) juce::Random::getSystemRandom().nextInt (0x7ffffff0) + 1u;
}

//==============================================================================
Settings NocturneProcessor::currentSettings() const
{
    auto idx = [this] (const juce::String& id) { return (int) std::lround (apvts.getRawParameterValue (id)->load()); };
    auto val = [this] (const juce::String& id) { return (double) apvts.getRawParameterValue (id)->load(); };

    Settings s;
    s.key = idx (ID::key);
    s.scale = idx (ID::scale);
    s.style = idx (ID::style);
    static const int barChoices[] = { 2, 4, 8 };
    s.bars = barChoices[juce::jlimit (0, 2, idx (ID::bars))];
    s.chordRate = idx (ID::rate);
    s.chordRhythm = idx (ID::rhythm);
    s.complexity = val (ID::complexity);
    s.density = val (ID::density);
    s.swing = val (ID::swing);
    s.humanize = val (ID::humanize);
    s.melodyOctave = idx (ID::octave);
    s.bass = val (ID::outBass) > 0.5;
    s.melodyMode = idx (ID::melodyMode);
    s.chordSeed = chordSeed;
    s.melodySeed = melodySeed;
    s.humanizeSeed = humanizeSeed.load();
    s.overrides = overrides;
    return s;
}

void NocturneProcessor::regenerate()
{
    auto p = std::make_shared<const Pattern> (generate (currentSettings()));

    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        pendingPattern = p;
    }
    patternDirty.store (true);

    // keep the old pattern alive until the audio thread has let go of it
    if (pattern) retired.push_back (pattern);
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [] (const auto& r) { return r.use_count() <= 1; }),
                   retired.end());
    pattern = p;

    if (onPatternChanged) onPatternChanged();
}

void NocturneProcessor::pushHistory()
{
    history.push_back ({ chordSeed, melodySeed, overrides });
    if (history.size() > 64) history.erase (history.begin());
}

// NEW CHORDS / NEW ALL start a fresh progression (hand-picked chords are dropped);
// NEW MELODY keeps the chords exactly as they are.
void NocturneProcessor::newChords() { pushHistory(); chordSeed = randomSeed(); overrides.clear(); regenerate(); }
void NocturneProcessor::newMelody() { pushHistory(); melodySeed = randomSeed(); regenerate(); }
void NocturneProcessor::newAll()    { pushHistory(); chordSeed = randomSeed(); melodySeed = randomSeed(); overrides.clear(); regenerate(); }

void NocturneProcessor::undo()
{
    if (history.empty()) return;
    chordSeed = history.back().chordSeed;
    melodySeed = history.back().melodySeed;
    overrides = history.back().overrides;
    history.pop_back();
    regenerate();
}

void NocturneProcessor::setChordOverride (const ChordOverride& ov)
{
    pushHistory();
    clearChordOverride (ov.start);
    overrides.push_back (ov);
    regenerate();
}

void NocturneProcessor::resetChordOverride (double start)
{
    pushHistory();
    clearChordOverride (start);
    regenerate();
}

void NocturneProcessor::clearChordOverride (double start)
{
    overrides.erase (std::remove_if (overrides.begin(), overrides.end(),
                                     [start] (const ChordOverride& o) { return std::abs (o.start - start) < 1.0e-6; }),
                     overrides.end());
}

void NocturneProcessor::setPreviewPlaying (bool shouldPlay)
{
    if (shouldPlay && ! previewPlaying.load()) previewRestart.store (true);
    previewPlaying.store (shouldPlay);
}

//==============================================================================
void NocturneProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    synth.setCurrentPlaybackSampleRate (sr);
    active.clear();
    active.reserve (256);
    wasPlaying = false;
}

bool NocturneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void NocturneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    midi.clear(); // incoming MIDI is not used in V1
    const int n = buffer.getNumSamples();

    if (patternDirty.exchange (false))
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        audioPattern = pendingPattern;
    }

    // ---- transport
    double bpm = 90.0, ppq = 0.0;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) ppq = *p;
        }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    lastBpm.store (bpm);

    const double beatsPerSample = bpm / (60.0 * sampleRate);
    const bool preview = previewPlaying.load();
    if (previewRestart.exchange (false)) internalBeat = 0.0;

    if (! hostPlaying && preview)
    {
        ppq = internalBeat;
        internalBeat += n * beatsPerSample;
    }
    const bool playing = hostPlaying || preview;

    auto allNotesOff = [&] (int offset)
    {
        for (const auto& a : active)
            midi.addEvent (juce::MidiMessage::noteOff (a.channel, a.note), offset);
        active.clear();
    };

    if (! playing || ! audioPattern)
    {
        if (! active.empty()) allNotesOff (0);
        wasPlaying = false;
        playheadBeat.store (-1.0);
    }
    else
    {
        const double s = ppq, e = ppq + n * beatsPerSample;
        if (! wasPlaying || std::abs (s - lastEndBeat) > 0.01) // start or jump
            allNotesOff (0);

        auto offsetOf = [&] (double beat) { return juce::jlimit (0, n - 1, (int) ((beat - s) / beatsPerSample)); };

        // note-offs first
        for (auto it = active.begin(); it != active.end();)
        {
            if (it->endBeat < e)
            {
                midi.addEvent (juce::MidiMessage::noteOff (it->channel, it->note), offsetOf (it->endBeat));
                it = active.erase (it);
            }
            else ++it;
        }

        // note-ons
        const auto& pat = *audioPattern;
        const double L = pat.lengthBeats;
        if (L > 0 && e > 0)
        {
            struct Part { const std::vector<NoteEvent>* notes; int channel; bool on; };
            const Part parts[] = {
                { &pat.chordNotes, kChannelChords, pOutChords->load() > 0.5f },
                { &pat.bassNotes,  kChannelBass,   pOutBass->load() > 0.5f && pOutChords->load() > 0.5f },
                { &pat.melody,     kChannelMelody, pOutMelody->load() > 0.5f },
            };
            const long long k0 = (long long) std::floor (juce::jmax (0.0, s) / L);
            const long long k1 = (long long) std::floor (e / L);
            for (long long k = k0; k <= k1; ++k)
                for (const auto& part : parts)
                {
                    if (! part.on) continue;
                    for (const auto& ev : *part.notes)
                    {
                        const double abs = (double) k * L + ev.start;
                        if (abs < s || abs >= e || abs < 0) continue;
                        const int off = offsetOf (abs);
                        // retrigger: close the same note if it's still sounding
                        for (auto it = active.begin(); it != active.end();)
                        {
                            if (it->note == ev.pitch && it->channel == part.channel)
                            {
                                midi.addEvent (juce::MidiMessage::noteOff (it->channel, it->note), off);
                                it = active.erase (it);
                            }
                            else ++it;
                        }
                        midi.addEvent (juce::MidiMessage::noteOn (part.channel, ev.pitch, (juce::uint8) ev.velocity), off);
                        active.push_back ({ ev.pitch, part.channel, abs + ev.length });
                    }
                }
        }

        wasPlaying = true;
        lastEndBeat = e;
        playheadBeat.store (L > 0 ? std::fmod (juce::jmax (0.0, s), L) : -1.0);
    }

    // ---- built-in preview sound
    // (always rendered so the voices stay in sync, then muted if switched off)
    synth.renderNextBlock (buffer, midi, 0, n);
    if (pPreview->load() > 0.5f) buffer.applyGain (pPreviewVol->load());
    else                         buffer.clear();
}

//==============================================================================
juce::AudioProcessorEditor* NocturneProcessor::createEditor() { return new NocturneEditor (*this); }

void NocturneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("chordSeed", (juce::int64) chordSeed, nullptr);
    state.setProperty ("melodySeed", (juce::int64) melodySeed, nullptr);
    state.removeChild (state.getChildWithName ("Overrides"), nullptr);
    juce::ValueTree ovs ("Overrides");
    for (const auto& o : overrides)
    {
        juce::ValueTree t ("Ov");
        t.setProperty ("start", o.start, nullptr);
        t.setProperty ("kind", o.kind, nullptr);
        t.setProperty ("degree", o.degree, nullptr);
        t.setProperty ("variant", o.variant, nullptr);
        ovs.appendChild (t, nullptr);
    }
    state.appendChild (ovs, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void NocturneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.hasType (apvts.state.getType()))
        {
            chordSeed = (uint32_t) (juce::int64) tree.getProperty ("chordSeed", (juce::int64) chordSeed);
            melodySeed = (uint32_t) (juce::int64) tree.getProperty ("melodySeed", (juce::int64) melodySeed);
            overrides.clear();
            for (auto t : tree.getChildWithName ("Overrides"))
                overrides.push_back ({ (double) t.getProperty ("start"), (int) t.getProperty ("kind"),
                                       (int) t.getProperty ("degree"), (int) t.getProperty ("variant") });
            apvts.replaceState (tree);
            triggerAsyncUpdate();
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NocturneProcessor(); }
