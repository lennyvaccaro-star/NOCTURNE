#include "Theory.h"
#include <algorithm>

namespace nocturne
{
static const std::array<std::array<int, 7>, NumScales> kScales = {{
    { 0, 2, 4, 5, 7, 9, 11 },  // Major
    { 0, 2, 3, 5, 7, 8, 10 },  // Minor
    { 0, 2, 3, 5, 7, 9, 10 },  // Dorian
    { 0, 2, 4, 5, 7, 9, 10 },  // Mixolydian
    { 0, 2, 4, 6, 7, 9, 11 },  // Lydian
    { 0, 1, 3, 5, 7, 8, 10 },  // Phrygian
    { 0, 2, 3, 5, 7, 8, 11 },  // Harmonic minor
    { 0, 2, 3, 5, 7, 9, 11 },  // Melodic minor
}};

static const char* kScaleNames[NumScales] = {
    "Major", "Minor", "Dorian", "Mixolydian", "Lydian", "Phrygian", "Harmonic Minor", "Melodic Minor"
};

const std::array<int, 7>& scaleIntervals (int scale) { return kScales[(size_t) std::clamp (scale, 0, NumScales - 1)]; }
const char* scaleName (int scale)                     { return kScaleNames[std::clamp (scale, 0, NumScales - 1)]; }

bool scaleIsMinorish (int scale)
{
    return scale == Minor || scale == Dorian || scale == Phrygian || scale == HarmonicMinor || scale == MelodicMinor;
}

std::string pitchName (int pc, bool useFlats)
{
    static const char* flats[12]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    static const char* sharps[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return useFlats ? flats[pcMod (pc)] : sharps[pcMod (pc)];
}

bool keyUsesFlats (int keyPc, int scale)
{
    keyPc = pcMod (keyPc);
    if (scaleIsMinorish (scale))
    {
        // minor keys: E, B, F#, C# minor use sharps
        return ! (keyPc == 4 || keyPc == 11 || keyPc == 6 || keyPc == 1);
    }
    // major keys: G, D, A, E, B use sharps
    return ! (keyPc == 7 || keyPc == 2 || keyPc == 9 || keyPc == 4 || keyPc == 11);
}

//==============================================================================
bool Chord::has (int interval) const
{
    return std::find (ivs.begin(), ivs.end(), interval) != ivs.end();
}

bool Chord::hasPc (int pc) const
{
    for (int iv : ivs)
        if (pcMod (root + iv) == pcMod (pc))
            return true;
    return false;
}

std::vector<int> Chord::pitchClasses() const
{
    std::vector<int> out;
    for (int iv : ivs)
    {
        int pc = pcMod (root + iv);
        if (std::find (out.begin(), out.end(), pc) == out.end())
            out.push_back (pc);
    }
    return out;
}

int Chord::third() const
{
    if (has (4)) return 4;
    if (has (3)) return 3;
    if (has (5)) return 5;
    if (has (2)) return 2;
    return -1;
}

int Chord::seventh() const
{
    if (has (11)) return 11;
    if (has (10)) return 10;
    if (has (9))  return 9;
    return -1;
}

void Chord::add (int interval)
{
    if (! has (interval))
    {
        ivs.push_back (interval);
        std::sort (ivs.begin(), ivs.end());
    }
}

void Chord::remove (int interval)
{
    ivs.erase (std::remove (ivs.begin(), ivs.end(), interval), ivs.end());
}

std::string Chord::name (bool useFlats) const
{
    const bool maj3 = has (4), min3 = has (3);
    const bool sus4 = ! maj3 && ! min3 && has (5);
    const bool sus2 = ! maj3 && ! min3 && ! sus4 && has (2);
    const bool dim5 = has (6) && ! has (7);
    const bool aug5 = has (8) && ! has (7) && maj3;
    const int s7 = has (11) ? 11 : (has (10) ? 10 : -1);
    const bool dim7 = min3 && dim5 && has (9) && s7 < 0;
    const bool six = has (9) && ! dim7 && s7 < 0;
    const bool n9 = has (14), b9 = has (13), s9 = has (15);
    const bool n11 = has (17), s11 = has (18), b13 = has (20), n13 = has (21);

    std::string q;
    if (dim7)                 q = "dim7";
    else if (min3 && dim5)    q = (s7 == 10) ? (n9 ? "m9b5" : "m7b5") : "dim";
    else if (aug5)            q = (s7 == 10) ? "7#5" : (s7 == 11 ? "maj7#5" : "aug");
    else if (sus4 || sus2)
    {
        std::string s = sus4 ? "sus4" : "sus2";
        if (s7 == 10)       q = std::string (n13 ? "13" : (n9 ? "9" : "7")) + s;
        else if (s7 == 11)  q = "maj7" + s;
        else                q = s + ((n9 && sus4) ? "(add9)" : "");
    }
    else if (min3)
    {
        if (s7 == 10)       q = n13 ? "m13" : (n11 ? (n9 ? "m11" : "m7(11)") : (n9 ? "m9" : "m7"));
        else if (s7 == 11)  q = n9 ? "m(maj9)" : "m(maj7)";
        else if (six)       q = n9 ? "m6/9" : "m6";
        else                q = n9 ? "m(add9)" : "m";
    }
    else
    {
        if (s7 == 10)       q = n13 ? "13" : (n9 ? "9" : "7");
        else if (s7 == 11)  q = n13 ? "maj13" : (n9 ? "maj9" : "maj7");
        else if (six)       q = n9 ? "6/9" : "6";
        else                q = n9 ? "add9" : "";
    }

    std::vector<std::string> alts;
    if (b9)  alts.push_back ("b9");
    if (s9)  alts.push_back ("#9");
    if (s11) alts.push_back ("#11");
    if (b13) alts.push_back ("b13");
    if (! alts.empty())
    {
        q += "(";
        for (size_t i = 0; i < alts.size(); ++i)
            q += (i ? "," : "") + alts[i];
        q += ")";
    }

    return pitchName (root, useFlats) + q;
}

//==============================================================================
Chord diatonicChord (int keyPc, int scale, int degree, const ExtensionChoice& ext)
{
    const auto& sc = scaleIntervals (scale);
    const int d = ((degree % 7) + 7) % 7;
    const int r = sc[(size_t) d];
    auto iv = [&] (int k) { return pcMod (sc[(size_t) ((d + k) % 7)] - r); };

    const int third = iv (2), fifth = iv (4), sev = iv (6);
    const int ninth = iv (1) + 12, eleventh = iv (3) + 12, thirteenth = iv (5) + 12;

    Chord c;
    c.root = pcMod (keyPc + r);
    c.ivs = { 0, third, fifth };

    const bool dim = (third == 3 && fifth == 6);
    const bool hasSeventh = ext.seventh || dim; // a bare diminished triad sounds thin: make it m7b5 / dim7
    if (hasSeventh)
        c.add (sev);

    if (ext.ninth && ninth == 14)
        c.add (14);

    if (ext.eleventh)
    {
        if (eleventh == 17 && third == 3)      c.add (17); // m11
        else if (eleventh == 18 && third == 4) c.add (18); // #11 (lydian colour)
    }

    if (ext.thirteenth && hasSeventh && thirteenth == 21 && ! dim)
        c.add (21);

    if (ext.sus)
    {
        if (third == 4 && sev == 10 && c.has (10))
        {
            c.remove (4);
            c.add (5);           // 7sus4 / 9sus4
        }
        else if (! hasSeventh && ninth == 14 && fifth == 7)
        {
            c.remove (third);
            c.add (2);           // sus2
        }
    }

    if (ext.add9 && ! hasSeventh && ninth == 14 && ! c.has (2))
        c.add (14);

    return c;
}

bool isAvoidNote (int pc, const Chord& c)
{
    if (c.hasPc (pc))
        return false;
    for (int t : c.pitchClasses())
        if (pcMod (pc - t) == 1)
            return true;
    return false;
}
} // namespace nocturne
