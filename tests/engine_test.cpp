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

int main (int argc, char**)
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
                        for (int mode = 0; mode < NumMelodyModes; ++mode)
                        {
                            Settings s;
                            s.style = style; s.scale = scale; s.bars = bars; s.chordRate = rate; s.chordRhythm = rh;
                            s.key = (int) (seed * 5) % 12;
                            s.complexity = (seed % 3) * 0.5; s.density = (seed % 4) / 3.0;
                            s.swing = (seed % 2) * 0.6; s.humanize = 0.4; s.bass = seed % 2;
                            s.melodyOctave = 3 + (int) seed % 3;
                            s.chordSeed = seed * 31; s.melodySeed = seed * 17; s.melodyMode = mode; s.humanizeSeed = seed;
                            checkPattern (generate (s), s);
                            ++count;
                        }

    // melody shape statistics per mode (big leaps, range, notes per bar)
    for (int mode = 0; mode < NumMelodyModes; ++mode)
    {
        int notes = 0, bigLeaps = 0, steps = 0, intervals = 0, minP = 127, maxP = 0;
        for (uint32_t seed = 1; seed <= 200; ++seed)
        {
            Settings s; s.melodyMode = mode; s.melodySeed = seed; s.chordSeed = seed * 7; s.style = (int) seed % NumStyles;
            auto p = generate (s);
            notes += (int) p.melody.size();
            for (size_t i = 1; i < p.melody.size(); ++i)
            {
                int d = std::abs (p.melody[i].pitch - p.melody[i - 1].pitch);
                ++intervals; if (d > 7) ++bigLeaps; if (d <= 2) ++steps;
            }
            for (auto& m : p.melody) { minP = std::min (minP, m.pitch); maxP = std::max (maxP, m.pitch); }
        }
        std::printf ("%-8s notes/bar %.1f | steps %.0f%% | leaps>5th %.1f%% | range %d-%d\n", melodyModeName (mode),
                     notes / 800.0, 100.0 * steps / intervals, 100.0 * bigLeaps / intervals, minP, maxP);
    }

    // chord overrides
    {
        Settings s; s.chordSeed = 3; s.melodySeed = 4;
        auto p = generate (s);
        auto opts = chordOptions (s, p, 1);
        CHECK (opts.size() > 20, "too few chord options");
        s.overrides.push_back (opts[3].ov);
        auto q = generate (s);
        CHECK (q.chords[1].edited, "override not applied");
        std::printf ("override slot 1: %s -> %s (%zu options)\n", p.chords[1].name.c_str(), q.chords[1].name.c_str(), opts.size());
        s.key = 5; auto t = generate (s);
        CHECK (t.chords[1].edited, "override lost on transpose");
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
