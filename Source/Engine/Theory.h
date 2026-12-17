#pragma once
#include <array>
#include <string>
#include <vector>

namespace nocturne
{
enum ScaleType
{
    Major = 0, Minor, Dorian, Mixolydian, Lydian, Phrygian, HarmonicMinor, MelodicMinor, NumScales
};

const std::array<int, 7>& scaleIntervals (int scale);
const char* scaleName (int scale);
bool scaleIsMinorish (int scale);

// Note names, spelled with flats or sharps depending on the key
std::string pitchName (int pitchClass, bool useFlats);
bool keyUsesFlats (int keyPc, int scale);

inline int pcMod (int x) { return ((x % 12) + 12) % 12; }

struct Chord
{
    int root = 0;              // absolute pitch class 0..11
    std::vector<int> ivs;      // semitone intervals above the root (0 included, may exceed 12)

    bool has (int interval) const;
    bool hasPc (int pc) const;            // any chord tone with this pitch class
    std::vector<int> pitchClasses() const; // unique absolute pitch classes
    int third() const;                    // 3, 4, 5 (sus4), 2 (sus2) or -1
    int seventh() const;                  // 9 (dim7 / 6th), 10, 11 or -1
    bool isDominant() const   { return has (4) && has (10); }
    bool isDiminished() const { return has (3) && has (6); }
    bool isMinor() const      { return has (3) && ! has (6); }
    void add (int interval);
    void remove (int interval);
    std::string name (bool useFlats) const;
};

// Build the diatonic chord on a scale degree (0-based), with optional extensions.
struct ExtensionChoice
{
    bool seventh = true, ninth = false, eleventh = false, thirteenth = false;
    bool sus = false, add9 = false;
};
Chord diatonicChord (int keyPc, int scale, int degree, const ExtensionChoice& ext);

// Avoid-note check for melodies: a non-chord tone a half step above a chord tone.
bool isAvoidNote (int pc, const Chord& c);
} // namespace nocturne
