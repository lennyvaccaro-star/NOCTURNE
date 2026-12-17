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

    // Chords and bass live in ONE track (same channel), the melody in its own track.
    struct Track { std::vector<const std::vector<NoteEvent>*> lists; int channel; const char* name; };
    std::vector<Track> tracks;
    if ((parts & (PartChords | PartBass)) != 0)
    {
        Track t { {}, 1, "NOCTURNE Chords" };
        if (parts & PartChords) t.lists.push_back (&p.chordNotes);
        if (parts & PartBass)   t.lists.push_back (&p.bassNotes);
        tracks.push_back (t);
    }
    if (parts & PartMelody)
        tracks.push_back ({ { &p.melody }, 2, "NOCTURNE Melody" });

    bool first = true;
    for (const auto& tr : tracks)
    {
        bool any = false;
        for (auto* l : tr.lists) any = any || ! l->empty();
        if (! any) continue;

        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, tr.name), 0);
        if (first)
        {
            seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / juce::jmax (20.0, bpm))), 0);
            seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
            first = false;
        }
        for (auto* l : tr.lists) addNotes (seq, *l, tr.channel);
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
    juce::String what = (parts & PartMelody) == 0 ? "Chords" : (parts == PartMelody ? "Melody" : "Full");
    juce::String key = juce::String (p.keyName).replace (" Harmonic Minor", "m-harm").replace (" Melodic Minor", "m-mel")
                                               .replace (" Major", "").replace (" Minor", "m").replace (" ", "-");
    juce::String st = juce::String (styleName (style)).removeCharacters (" /-");
    return "NOCTURNE_" + what + "_" + key + "_" + st + "_" + juce::String (juce::roundToInt (bpm)) + "bpm.mid";
}
} // namespace nocturne
