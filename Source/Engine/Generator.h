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
const char* chordRateName (int);
const char* chordRhythmName (int);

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
    uint32_t chordSeed = 1;
    uint32_t melodySeed = 1;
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
} // namespace nocturne
