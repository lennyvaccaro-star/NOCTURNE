#include "MidiExport.h"

namespace nocturne
{
static void addNotes (juce::MidiMessageSequence& seq, const std::vector<NoteEvent>& notes, int channel)
{
    constexpr double ppq = 960.0;
    for (const auto& n : notes)
    {
        const double on = std::round (n.start * ppq);
        const double off = std::round ((n.start + n.length) * ppq);
        seq.addEvent (juce::MidiMessage::noteOn (channel, n.pitch, (juce::uint8) n.velocity), on);
        seq.addEvent (juce::MidiMessage::noteOff (channel, n.pitch), juce::jmax (on + 1.0, off));
    }
}

juce::File writeMidiFile (const Pattern& p, int parts, double bpm, const juce::File& file)
{
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (960);

    struct Part { int flag; const std::vector<NoteEvent>* notes; int channel; const char* name; };
    const Part all[] = {
        { PartChords, &p.chordNotes, 1, "NOCTURNE Chords" },
        { PartBass,   &p.bassNotes,  3, "NOCTURNE Bass" },
        { PartMelody, &p.melody,     2, "NOCTURNE Melody" },
    };

    bool first = true;
    for (const auto& part : all)
    {
        if ((parts & part.flag) == 0 || part.notes->empty()) continue;
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, part.name), 0);
        if (first)
        {
            seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / juce::jmax (20.0, bpm))), 0);
            seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
            first = false;
        }
        addNotes (seq, *part.notes, part.channel);
        seq.addEvent (juce::MidiMessage::endOfTrack(), p.lengthBeats * 960.0);
        seq.updateMatchedPairs();
        mf.addTrack (seq);
    }

    file.deleteFile();
    if (auto out = file.createOutputStream())
    {
        mf.writeTo (*out, mf.getNumTracks() > 1 ? 1 : 0);
        out->flush();
    }
    return file;
}

juce::String exportFileName (const Pattern& p, int parts, int style, double bpm)
{
    juce::String what = parts == PartChords ? "Chords" : parts == PartMelody ? "Melody" : parts == PartBass ? "Bass" : "Full";
    juce::String key = juce::String (p.keyName).replace (" Harmonic Minor", "m-harm").replace (" Melodic Minor", "m-mel")
                                               .replace (" Major", "").replace (" Minor", "m").replace (" ", "-");
    juce::String st = juce::String (styleName (style)).removeCharacters (" /-");
    return "NOCTURNE_" + what + "_" + key + "_" + st + "_" + juce::String (juce::roundToInt (bpm)) + "bpm.mid";
}
} // namespace nocturne
