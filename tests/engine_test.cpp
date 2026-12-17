// Console test for the NOCTURNE engine (no JUCE needed).
// Prints progressions + melodies and checks basic musical sanity rules.
#include "../Source/Engine/Generator.h"
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace nocturne;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static void checkPattern (const Pattern& p, const Settings& s)
{
    CHECK (! p.chords.empty(), "no chords");
    CHECK (! p.melody.empty(), "no melody");
    for (auto* list : { &p.chordNotes, &p.bassNotes, &p.melody })
        for (auto& e : *list)
        {
            CHECK (e.pitch >= 24 && e.pitch <= 100, "pitch out of range %d", e.pitch);
            CHECK (e.start >= 0 && e.start < p.lengthBeats, "start out of range %f", e.start);
            CHECK (e.start + e.length <= p.lengthBeats + 1e-6, "note past the end");
            CHECK (e.velocity >= 1 && e.velocity <= 127, "velocity");
            CHECK (e.length > 0, "zero length");
        }
    for (size_t i = 0; i + 1 < p.melody.size(); ++i)
        CHECK (p.melody[i].start + p.melody[i].length <= p.melody[i + 1].start + 1e-6, "melody overlap");

    // strong melody notes (>= half a beat) should not be avoid notes against the sounding chord
    int avoid = 0, total = 0;
    for (auto& m : p.melody)
    {
        if (m.length < 0.45) continue;
        for (auto& sl : p.chords)
            if (m.start >= sl.start - 0.3 && m.start < sl.start + sl.length - 0.3)
            {
                ++total;
                if (isAvoidNote (m.pitch % 12, sl.chord)) ++avoid;
                break;
            }
    }
    CHECK (total == 0 || avoid * 4 <= total, "too many avoid notes %d/%d (style %d)", avoid, total, s.style);
}

int main (int argc, char** argv)
{
    const bool verbose = argc > 1;
    for (int style = 0; style < NumStyles; ++style)
    {
        Settings s;
        s.style = style;
        s.scale = styleDefaultScale (style);
        s.key = 0;
        s.complexity = 0.6;
        s.chordSeed = 11; s.melodySeed = 5;
        auto p = generate (s);
        std::printf ("%-16s %-14s |", styleName (style), p.keyName.c_str());
        for (auto& c : p.chords) std::printf (" %s", c.name.c_str());
        std::printf ("\n");
        if (verbose)
        {
            std::printf ("   melody:");
            for (auto& m : p.melody) std::printf (" %d@%.2f", m.pitch, m.start);
            std::printf ("\n");
        }
    }

    // fuzz every parameter combination for crashes / rule breaks
    int count = 0;
    for (int style = 0; style < NumStyles; ++style)
        for (int scale = 0; scale < NumScales; ++scale)
            for (int bars : { 2, 4, 8 })
                for (int rate = 0; rate < NumChordRates; ++rate)
                    for (int rh = 0; rh < NumChordRhythms; ++rh)
                        for (uint32_t seed = 1; seed <= 6; ++seed)
                        {
                            Settings s;
                            s.style = style; s.scale = scale; s.bars = bars; s.chordRate = rate; s.chordRhythm = rh;
                            s.key = (int) (seed * 5) % 12;
                            s.complexity = (seed % 3) * 0.5; s.density = (seed % 4) / 3.0;
                            s.swing = (seed % 2) * 0.6; s.humanize = 0.4; s.bass = seed % 2;
                            s.melodyOctave = 3 + (int) seed % 3;
                            s.chordSeed = seed * 31; s.melodySeed = seed * 17;
                            checkPattern (generate (s), s);
                            ++count;
                        }

    // determinism
    Settings s; s.chordSeed = 42; s.melodySeed = 9;
    auto a = generate (s), b = generate (s);
    CHECK (a.melody.size() == b.melody.size() && a.chords.size() == b.chords.size(), "not deterministic");

    // complexity 0 vs 1 should differ in colour
    s.complexity = 0.0; auto simple = generate (s);
    s.complexity = 1.0; auto rich = generate (s);
    std::printf ("\ncomplexity 0: ");
    for (auto& c : simple.chords) std::printf ("%s ", c.name.c_str());
    std::printf ("\ncomplexity 1: ");
    for (auto& c : rich.chords) std::printf ("%s ", c.name.c_str());
    std::printf ("\n\n%d patterns tested, %d failures\n", count, failures);
    return failures == 0 ? 0 : 1;
}
