#pragma once
#include "Theory.h"
#include <cstdint>
#include <string>
#include <vector>

namespace nocturne
{
enum Style
{
    LateNightRnB = 0, NeoSoul, TrapSoul, Gospel, Jazz, Bossa, PopAfro, Cinematic, NumStyles
};
const char* styleName (int style);
int styleDefaultScale (int style);

enum ChordRate   { OnePerBar = 0, TwoPerBar, Mixed, NumChordRates };
enum ChordRhythm { RhythmAuto = 0, RhythmSustain, RhythmPush, RhythmPulse, RhythmComp, NumChordRhythms };
enum MelodyMode  { MelodyTopline = 0, MelodyLead, MelodyRiff, NumMelodyModes };
const char* chordRateName (int);
const char* chordRhythmName (int);
const char* melodyModeName (int);

// A chord the user picked by hand for one slot (identified by its start beat).
// Stored relative to the key / scale so it follows transpositions.
enum OverrideKind { OverrideDiatonic = 0, OverrideSecondaryDominant, OverrideBorrowed, OverrideTritoneSub };
struct ChordOverride
{
    double start = 0;
    int kind = OverrideDiatonic;
    int degree = 0;   // 0-based scale degree (diatonic / borrowed)
    int variant = 1;  // 0 triad, 1 seventh, 2 ninth, 3 sus, 4 rich (9/11/13)
};

struct Settings
{
    int key = 0;               // pitch class of the tonic
    int scale = Minor;
    int style = LateNightRnB;
    int bars = 4;              // 2, 4 or 8
    int chordRate = OnePerBar;
    int chordRhythm = RhythmAuto;
    double complexity = 0.5;   // 0..1  extensions & substitutions
    double density = 0.5;      // 0..1  melody notes per bar
    double swing = 0.0;        // 0..1  16th swing
    double humanize = 0.3;     // 0..1  timing / velocity / strum
    int melodyOctave = 5;      // melody centred around this octave (C4 = 60)
    bool bass = true;
    int melodyMode = MelodyTopline;
    uint32_t chordSeed = 1;
    uint32_t melodySeed = 1;
    uint32_t humanizeSeed = 1;            // re-rolled each time the Humanize knob moves
    std::vector<ChordOverride> overrides; // hand-picked chords
};

struct NoteEvent
{
    int pitch = 60;
    double start = 0;     // in beats (quarter notes)
    double length = 1;
    int velocity = 90;
};

struct ChordSlot
{
    double start = 0, length = 4;
    Chord chord;
    std::string name;
    bool edited = false;
};

struct Pattern
{
    double lengthBeats = 16;
    std::vector<ChordSlot> chords;
    std::vector<NoteEvent> chordNotes;
    std::vector<NoteEvent> bassNotes;
    std::vector<NoteEvent> melody;
    std::string keyName;  // e.g. "C minor"
    bool useFlats = true;
};

Pattern generate (const Settings& s);

// Alternatives offered when clicking a chord name
struct ChordOption
{
    std::string group;   // "In key", "Borrowed", "Colour"
    std::string label;   // e.g. "ii  -  Dm9"
    ChordOverride ov;
};
std::vector<ChordOption> chordOptions (const Settings& s, const Pattern& p, int slotIndex);
} // namespace nocturne
