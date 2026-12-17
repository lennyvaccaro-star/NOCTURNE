#include "Generator.h"
#include "Rng.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <cctype>

namespace nocturne
{
namespace
{
//==============================================================================
// Style profiles: the "taste" of each genre.
struct StyleProfile
{
    const char* name;
    int defaultScale;
    std::vector<std::vector<int>> progs;           // 1-based scale degrees, 4 chords each
    double p7, p9, p11, p13, pSus, pAdd9;          // extension probabilities
    double secDom, tritone, iiV, borrow, passDim, backdoor; // substitution weights (x complexity)
    int voicing;    // 0 close, 1 neo-soul spread, 2 gospel, 3 open / cinematic, 4 drop-2 jazz
    int rhythm;     // default ChordRhythm
    double sync, chrom, rest;                      // melody: syncopation, chromaticism, rests
    double centre;  // centre pitch of the chord voicings
};

const StyleProfile& profile (int s)
{
    static const std::vector<StyleProfile> P = {
        { "Late Night R&B", Minor,
          { { 4, 3, 2, 1 }, { 6, 4, 1, 5 }, { 2, 5, 3, 6 }, { 4, 5, 3, 6 }, { 1, 3, 4, 4 }, { 6, 5, 4, 3 }, { 1, 7, 6, 4 } },
          0.9, 0.7, 0.35, 0.25, 0.15, 0.4,   0.35, 0.15, 0.25, 0.35, 0.10, 0.15,   1, RhythmPush,    0.55, 0.20, 0.35, 61 },
        { "Neo-Soul", Dorian,
          { { 2, 5, 1, 6 }, { 3, 6, 2, 5 }, { 4, 4, 3, 6 }, { 1, 4, 3, 6 }, { 2, 3, 4, 5 }, { 1, 6, 2, 5 } },
          1.0, 0.9, 0.5, 0.5, 0.25, 0.5,     0.50, 0.35, 0.40, 0.45, 0.20, 0.25,   1, RhythmSustain, 0.65, 0.35, 0.30, 60 },
        { "Trap Soul", Minor,
          { { 1, 6, 3, 7 }, { 1, 4, 6, 5 }, { 6, 7, 1, 1 }, { 1, 7, 6, 7 }, { 4, 1, 6, 7 }, { 1, 6, 4, 5 } },
          0.8, 0.6, 0.3, 0.1, 0.1, 0.5,      0.15, 0.05, 0.10, 0.20, 0.00, 0.10,   3, RhythmSustain, 0.70, 0.15, 0.40, 60 },
        { "Gospel", Major,
          { { 1, 4, 1, 5 }, { 1, 3, 4, 5 }, { 4, 5, 3, 6 }, { 2, 5, 1, 4 }, { 6, 2, 5, 1 }, { 1, 6, 2, 5 } },
          0.9, 0.8, 0.2, 0.6, 0.4, 0.4,      0.70, 0.40, 0.50, 0.50, 0.50, 0.30,   2, RhythmPush,    0.45, 0.35, 0.25, 63 },
        { "Jazz", Major,
          { { 2, 5, 1, 1 }, { 1, 6, 2, 5 }, { 3, 6, 2, 5 }, { 1, 4, 3, 6 }, { 2, 5, 3, 6 } },
          1.0, 0.7, 0.3, 0.6, 0.15, 0.0,     0.60, 0.50, 0.50, 0.30, 0.25, 0.20,   4, RhythmComp,    0.50, 0.45, 0.30, 62 },
        { "Bossa", Major,
          { { 1, 2, 2, 5 }, { 1, 6, 2, 5 }, { 2, 5, 1, 4 }, { 1, 4, 3, 6 } },
          1.0, 0.8, 0.3, 0.3, 0.1, 0.0,      0.55, 0.30, 0.35, 0.30, 0.15, 0.10,   4, RhythmComp,    0.60, 0.30, 0.30, 62 },
        { "Pop / Afro", Major,
          { { 1, 5, 6, 4 }, { 6, 4, 1, 5 }, { 1, 4, 6, 5 }, { 4, 1, 5, 6 }, { 1, 6, 4, 5 } },
          0.35, 0.35, 0.05, 0.05, 0.15, 0.35, 0.15, 0.00, 0.10, 0.15, 0.00, 0.05,  0, RhythmPulse,   0.50, 0.10, 0.30, 63 },
        { "Cinematic", Minor,
          { { 1, 6, 3, 7 }, { 1, 6, 4, 5 }, { 1, 3, 7, 4 }, { 6, 4, 1, 5 }, { 1, 2, 6, 5 } },
          0.4, 0.6, 0.2, 0.1, 0.3, 0.6,      0.10, 0.00, 0.05, 0.35, 0.00, 0.10,   3, RhythmSustain, 0.25, 0.10, 0.35, 58 },
    };
    return P[(size_t) std::clamp (s, 0, (int) P.size() - 1)];
}

struct RawSlot
{
    double start, length;
    int degree;
    Chord chord;
    bool edited = false;
};

Chord makeChord (int root, std::vector<int> ivs)
{
    Chord c;
    c.root = pcMod (root);
    c.ivs = std::move (ivs);
    std::sort (c.ivs.begin(), c.ivs.end());
    return c;
}

// Dominant chord resolving to `target`, coloured to taste
Chord dominantOf (const Chord& target, double colour)
{
    Chord d = makeChord (target.root + 7, { 0, 4, 7, 10 });
    if (target.isMinor() || target.isDiminished()) d.add (13);   // V7(b9) into minor
    else if (colour < 0.5)                         d.add (14);   // V9
    else                                           { d.add (14); d.add (21); } // V13
    return d;
}

//==============================================================================
// Voicings
std::vector<std::vector<int>> candidateVoicings (std::vector<int> pcs, int lowest, int highest)
{
    std::sort (pcs.begin(), pcs.end());
    pcs.erase (std::unique (pcs.begin(), pcs.end()), pcs.end());
    const int m = (int) pcs.size();
    std::vector<std::vector<int>> out;
    if (m == 0) return out;

    for (int rot = 0; rot < m; ++rot)
    {
        for (int p0 = lowest; p0 <= highest; ++p0)
        {
            if (pcMod (p0) != pcs[(size_t) rot]) continue;

            std::vector<int> close { p0 };
            int p = p0;
            for (int j = 1; j < m; ++j)
            {
                int pc = pcs[(size_t) ((rot + j) % m)];
                int next = p + 1;
                while (pcMod (next) != pc) ++next;
                close.push_back (next);
                p = next;
            }
            out.push_back (close);

            if (m >= 4) // drop-2
            {
                auto d2 = close;
                d2[(size_t) (m - 2)] -= 12;
                std::sort (d2.begin(), d2.end());
                out.push_back (d2);
            }
            if (m >= 3) // open: 2nd lowest up an octave
            {
                auto op = close;
                op[1] += 12;
                std::sort (op.begin(), op.end());
                out.push_back (op);
            }
        }
    }
    return out;
}

double voicingCost (const std::vector<int>& v, const std::vector<int>& prev, const StyleProfile& st,
                    int variant, bool hasBass)
{
    double cost = 0;
    double mean = 0;
    for (int p : v) mean += p;
    mean /= (double) v.size();

    cost += std::abs (mean - st.centre) * 0.6;

    const int top = v.back(), bottom = v.front();
    const int minLow = hasBass ? 48 : 43;
    if (top > 81)        cost += (top - 81) * 3.0;
    if (bottom < minLow) cost += (minLow - bottom) * 3.0;
    if (top - bottom > 20) cost += (top - bottom - 20) * 1.0;

    for (size_t i = 1; i < v.size(); ++i)
    {
        int gap = v[i] - v[i - 1];
        int lower = v[i - 1];
        if (gap == 1)                          cost += (st.voicing == 1 ? 1.5 : 4.0);
        if (gap <= 2 && lower < 55)            cost += 3.0;
        if (gap >= 3 && gap <= 4 && lower < 50) cost += 2.0;
    }

    if (! prev.empty())
    {
        double vl = 0;
        for (int p : v)
        {
            int best = 99;
            for (int q : prev) best = std::min (best, std::abs (p - q));
            vl += best;
        }
        cost += vl * 0.5 + std::abs (top - prev.back()) * 0.8;
    }

    // variant 0 close, 1 drop-2, 2 open
    static const double pref[5][3] = {
        { 0.0, 2.0, 3.0 },   // close
        { 0.5, 0.0, -1.0 },  // neo-soul spread
        { 0.0, 1.0, 2.0 },   // gospel
        { 1.0, 0.5, -2.0 },  // open / cinematic
        { 0.5, -1.5, 0.5 },  // drop-2 jazz
    };
    cost += pref[std::clamp (st.voicing, 0, 4)][std::clamp (variant, 0, 2)];
    return cost;
}

std::vector<int> upperStructure (const Chord& c, bool hasBass)
{
    std::vector<int> ivs = c.ivs;
    const bool rootless = hasBass && ivs.size() >= 4;
    std::vector<int> up;
    for (int iv : ivs)
        if (! (rootless && iv == 0))
            up.push_back (iv);

    auto drop = [&] (int iv) {
        auto it = std::find (up.begin(), up.end(), iv);
        if (it != up.end() && up.size() > 4) { up.erase (it); return true; }
        return false;
    };
    drop (7);                                   // perfect 5th is the first to go
    if (std::find (up.begin(), up.end(), 21) != up.end()) drop (17);
    if (std::find (up.begin(), up.end(), 14) != up.end() && up.size() > 5) drop (0);
    while (up.size() > 5) up.erase (up.begin());

    std::vector<int> pcs;
    for (int iv : up) pcs.push_back (pcMod (c.root + iv));
    return pcs;
}

//==============================================================================
// Melody helpers
struct ScaleMap
{
    std::vector<int> pitches; // every MIDI pitch in the scale

    ScaleMap (int key, int scale)
    {
        const auto& sc = scaleIntervals (scale);
        build (key, std::vector<int> (sc.begin(), sc.end()));
    }

    ScaleMap (int key, const std::vector<int>& ivs) { build (key, ivs); }

    void build (int key, const std::vector<int>& ivs)
    {
        for (int p = 0; p < 128; ++p)
            for (int iv : ivs)
                if (pcMod (p - key) == iv) { pitches.push_back (p); break; }
    }

    int indexOf (int p) const // index of nearest scale pitch
    {
        auto it = std::lower_bound (pitches.begin(), pitches.end(), p);
        if (it == pitches.end()) return (int) pitches.size() - 1;
        int idx = (int) (it - pitches.begin());
        if (*it != p && idx > 0 && (p - pitches[(size_t) idx - 1]) < (*it - p)) --idx;
        return idx;
    }

    int step (int p, int steps) const
    {
        int idx = std::clamp (indexOf (p) + steps, 0, (int) pitches.size() - 1);
        return pitches[(size_t) idx];
    }
};

double toneWeight (const Chord& c, int pitch)
{
    switch (pcMod (pitch - c.root))
    {
        case 0:  return 0.6;
        case 3: case 4: return 1.2;
        case 7:  return 0.9;
        case 10: case 11: return 0.9;
        case 2:  return c.has (14) ? 1.15 : 0.0;
        case 5:  return c.has (17) || c.has (5) ? 1.0 : 0.0;
        case 9:  return c.has (21) || c.has (9) ? 0.7 : 0.0;
        default: return 0.5;
    }
}

int nearestChordTone (const Chord& c, int p, int lo, int hi)
{
    for (int d = 0; d < 12; ++d)
    {
        if (p - d >= lo && c.hasPc (p - d)) return p - d;
        if (p + d <= hi && c.hasPc (p + d)) return p + d;
    }
    return p;
}

struct Feel
{
    double laidBack;  // beats behind the grid at Humanize 100 %
    double jitter;    // +/- random timing
    double spread;    // extra random delay per note (chord notes don't start together)
    double velAmt;    // +/- velocity
    double lenAmt;    // +/- length ratio
};

void applyFeel (std::vector<NoteEvent>& ev, double swing, double humanize, const Feel& f, Rng& r)
{
    for (auto& e : ev)
    {
        // swing: off-beat 8ths up to a triplet feel, off-beat 16ths half as much
        const double frac = e.start - std::floor (e.start);
        double shift = 0.0;
        if (std::abs (frac - 0.5) < 0.01)                                     shift = swing / 6.0;
        else if (std::abs (frac - 0.25) < 0.01 || std::abs (frac - 0.75) < 0.01) shift = swing / 12.0;
        e.start += shift;
        e.length = std::max (0.06, e.length - shift);

        // humanize: laid back + random
        e.start += humanize * (f.laidBack + f.jitter * r.bipolar() + f.spread * r.uniform());
        e.length *= 1.0 + humanize * f.lenAmt * r.bipolar();
        e.length = std::max (0.06, e.length);
        e.velocity += (int) std::lround (humanize * f.velAmt * r.bipolar());
        e.velocity = std::clamp (e.velocity, 1, 127);
        e.start = std::max (0.0, e.start);
    }
    std::sort (ev.begin(), ev.end(), [] (const NoteEvent& a, const NoteEvent& b) {
        return a.start < b.start || (a.start == b.start && a.pitch < b.pitch);
    });
}

//==============================================================================
// Hand-picked chords
ExtensionChoice extFromVariant (int v)
{
    ExtensionChoice e;
    e.seventh    = v >= 1;
    e.ninth      = (v == 2 || v == 3 || v == 4);
    e.sus        = (v == 3);
    e.eleventh   = (v == 4);
    e.thirteenth = (v == 4);
    return e;
}

Chord buildOverride (const Settings& s, const ChordOverride& ov, const Chord& next)
{
    switch (ov.kind)
    {
        case OverrideBorrowed:
            return diatonicChord (s.key, scaleIsMinorish (s.scale) ? Major : Minor, ov.degree, extFromVariant (ov.variant));
        case OverrideSecondaryDominant:
            if (ov.variant == 0) return makeChord (next.root + 7, { 0, 4, 7, 10 });
            return dominantOf (next, ov.variant >= 2 ? 0.9 : 0.2);
        case OverrideTritoneSub:
            return makeChord (next.root + 1, { 0, 4, 7, 10, 14 }); // bII9 -> next
        default:
            return diatonicChord (s.key, s.scale, ov.degree, extFromVariant (ov.variant));
    }
}

//==============================================================================
// Melody v2: phrases, real rhythm cells, contour, hook repetition
using Cell = std::vector<std::pair<double, double>>; // (position in the bar, length) in beats

const std::vector<Cell>& toplineCallCells()
{
    static const std::vector<Cell> c = {
        { { 0.5, 0.25 }, { 0.75, 0.25 }, { 1.0, 0.5 }, { 1.5, 0.5 }, { 2.0, 1.0 }, { 3.25, 0.25 }, { 3.5, 0.5 } },
        { { 0.25, 0.25 }, { 0.5, 0.5 }, { 1.0, 0.75 }, { 1.75, 0.25 }, { 2.0, 0.5 }, { 2.5, 1.5 } },
        { { 0.0, 0.5 }, { 0.5, 0.25 }, { 0.75, 0.75 }, { 1.5, 0.5 }, { 2.0, 2.0 } },
        { { 0.5, 1.0 }, { 1.5, 0.5 }, { 2.0, 2.0 } },
        { { 0.0, 0.25 }, { 0.25, 0.25 }, { 0.5, 0.25 }, { 0.75, 0.25 }, { 1.0, 0.5 }, { 1.5, 0.25 }, { 1.75, 0.75 }, { 2.5, 0.5 }, { 3.0, 1.0 } },
        { { 0.75, 0.75 }, { 1.5, 0.25 }, { 1.75, 0.75 }, { 2.5, 0.5 }, { 3.0, 1.0 } },
        { { 0.0, 0.75 }, { 0.75, 0.25 }, { 1.0, 0.5 }, { 1.5, 0.5 }, { 2.0, 0.25 }, { 2.25, 0.25 }, { 2.5, 1.5 } },
        { { 0.25, 0.25 }, { 0.5, 0.25 }, { 0.75, 0.25 }, { 1.0, 1.0 }, { 2.25, 0.25 }, { 2.5, 0.25 }, { 2.75, 0.25 }, { 3.0, 1.0 } },
    };
    return c;
}

const std::vector<Cell>& toplineEndCells()
{
    static const std::vector<Cell> c = {
        { { 0.0, 0.5 }, { 0.5, 0.5 }, { 1.0, 1.5 } },
        { { 0.25, 0.25 }, { 0.5, 0.25 }, { 0.75, 0.75 }, { 1.5, 2.0 } },
        { { 0.0, 1.5 }, { 1.5, 0.5 }, { 2.0, 1.5 } },
        { { 0.5, 0.25 }, { 0.75, 0.25 }, { 1.0, 0.5 }, { 1.5, 0.5 }, { 2.0, 1.5 } },
        { { 0.0, 2.5 } },
        { { 0.0, 0.25 }, { 0.25, 0.25 }, { 0.5, 0.5 }, { 1.0, 0.25 }, { 1.25, 0.25 }, { 1.5, 0.5 }, { 2.0, 1.5 } },
        { { 0.0, 0.5 }, { 0.75, 0.25 }, { 1.0, 2.0 } },
    };
    return c;
}

const std::vector<Cell>& leadCells()
{
    static const std::vector<Cell> c = {
        { { 0, .5 }, { .5, .25 }, { .75, .25 }, { 1, .5 }, { 1.5, .5 }, { 2, .75 }, { 2.75, .25 }, { 3, .5 }, { 3.5, .5 } },
        { { 0, .25 }, { .25, .25 }, { .5, .5 }, { 1, .25 }, { 1.25, .25 }, { 1.5, 1 }, { 2.5, .25 }, { 2.75, .25 }, { 3, 1 } },
        { { .5, .5 }, { 1, .5 }, { 1.5, .25 }, { 1.75, .75 }, { 2.5, .5 }, { 3, .5 }, { 3.5, .5 } },
        { { 0, .75 }, { .75, .75 }, { 1.5, .5 }, { 2, .25 }, { 2.25, .25 }, { 2.5, .5 }, { 3, 1 } },
        { { 0, 1 }, { 1, .5 }, { 1.5, .5 }, { 2, 2 } },
        { { 0, .25 }, { .25, .25 }, { .5, .25 }, { .75, .25 }, { 1, .5 }, { 1.5, .25 }, { 1.75, .25 }, { 2, .5 }, { 2.5, .25 }, { 2.75, .25 }, { 3, .5 }, { 3.5, .5 } },
    };
    return c;
}

const std::vector<Cell>& riffRhythms()
{
    static const std::vector<Cell> c = {
        { { 0, .75 }, { .75, .75 }, { 1.5, .5 }, { 2, .75 }, { 2.75, .75 }, { 3.5, .5 } },                            // 3-3-2 x2
        { { 0, .5 }, { .5, .5 }, { 1, .5 }, { 1.5, .5 }, { 2, .5 }, { 2.5, .5 }, { 3, .5 }, { 3.5, .5 } },            // straight 8ths
        { { 0, .5 }, { .75, .25 }, { 1, .5 }, { 1.5, .5 }, { 2, .5 }, { 2.75, .25 }, { 3, .5 }, { 3.5, .5 } },
        { { 0, .25 }, { .25, .25 }, { .5, .5 }, { 1, .25 }, { 1.25, .25 }, { 1.5, .5 }, { 2, .25 }, { 2.25, .25 }, { 2.5, .5 }, { 3, .25 }, { 3.25, .25 }, { 3.5, .5 } },
        { { 0, .25 }, { .25, .25 }, { .5, .25 }, { .75, .25 }, { 1, .25 }, { 1.25, .25 }, { 1.5, .25 }, { 1.75, .25 },
          { 2, .25 }, { 2.25, .25 }, { 2.5, .25 }, { 2.75, .25 }, { 3, .25 }, { 3.25, .25 }, { 3.5, .25 }, { 3.75, .25 } }, // 16ths
        { { 0, 1 }, { 1, .5 }, { 1.5, 1 }, { 2.5, .5 }, { 3, 1 } },                                                    // slow
    };
    return c;
}

int pickCell (const std::vector<Cell>& cells, double density, Rng& r, int avoid = -1)
{
    const double target = 2.0 + density * 8.0;
    std::vector<double> w;
    for (size_t i = 0; i < cells.size(); ++i)
    {
        double wt = std::exp (-std::abs ((double) cells[i].size() - target) / 1.6);
        if ((int) i == avoid) wt *= 0.1;
        w.push_back (wt);
    }
    return r.weighted (w);
}

struct MelodyCtx
{
    const Pattern& pat;
    ScaleMap full, pent;
    int centre, lo, hi;
    Rng& r;

    const Chord& chordAt (double t) const
    {
        t = std::fmod (t, pat.lengthBeats);
        if (t < 0) t += pat.lengthBeats;
        for (const auto& sl : pat.chords)
            if (t >= sl.start && t < sl.start + sl.length) return sl.chord;
        return pat.chords.back().chord;
    }

    // chord for a note: a long note just before a change belongs to the next chord (anticipation)
    const Chord& chordFor (double t, double len) const
    {
        const Chord& a = chordAt (t);
        if (len >= 0.75)
        {
            const Chord& b = chordAt (t + 0.5);
            if (&a != &b) return b;
        }
        return a;
    }
};

enum EndMode { EndNone = 0, EndOpen, EndStable };

int strongPitch (MelodyCtx& m, const Chord& c, int prev, double desired, int maxLeap, int endMode)
{
    std::vector<int> cands;
    std::vector<double> w;
    for (int p = m.lo; p <= m.hi; ++p)
    {
        if (! c.hasPc (p)) continue;
        const int rel = pcMod (p - c.root);
        if (endMode == EndStable && ! (rel == 0 || rel == 3 || rel == 4 || rel == 7)) continue;
        if (endMode == EndOpen && ! (rel == 7 || rel == 2 || rel == 3 || rel == 4 || rel == 10 || rel == 11)) continue;
        const int leap = std::abs (p - prev);
        const double dw = (endMode == EndStable) ? 0.9 : 0.45; // phrase endings really land where the contour says
        double score = std::abs (p - desired) * dw + leap * 0.3 - toneWeight (c, p) * 1.2;
        if (leap > maxLeap) score += (leap - maxLeap) * 1.5;
        if (p == prev) score += 1.0;
        cands.push_back (p);
        w.push_back (std::exp (-score * 1.3));
    }
    if (cands.empty()) return nearestChordTone (c, std::clamp ((int) std::lround (desired), m.lo, m.hi), m.lo, m.hi);
    return cands[(size_t) m.r.weighted (w)];
}

int weakPitch (MelodyCtx& m, int prev, double desired, bool pent)
{
    const ScaleMap& sm = pent ? m.pent : m.full;
    const double diff = desired - prev;
    int step = diff > 1.0 ? 1 : (diff < -1.0 ? -1 : (m.r.chance (0.5) ? 1 : -1));
    if (std::abs (diff) > 6.0 && m.r.chance (0.35)) step *= 2;
    int p = sm.step (prev, step);
    if (p > m.hi || p < m.lo) p = sm.step (prev, -step);
    return p;
}

double contour (int type, double phase)
{
    const double pi = 3.14159265358979;
    switch (type)
    {
        case 0:  return -1.0 + 6.0 * std::sin (pi * std::min (1.0, phase * 1.25)); // arch
        case 1:  return 5.0 - 9.0 * phase;                                        // falling (very R&B)
        default: return 1.0 + 7.0 * std::sin (pi * phase);                        // rise and fall
    }
}

// Generates pitches for one bar of rhythm
std::vector<int> genCellPitches (MelodyCtx& m, const Cell& cell, double barStart, double phaseOffset, double phaseSpan,
                                 int type, double bias, int endMode, int& prev, bool pent, int maxLeap, double repeatProb,
                                 double chrom)
{
    std::vector<int> out;
    for (size_t j = 0; j < cell.size(); ++j)
    {
        const double pos = cell[j].first, len = cell[j].second;
        const double t = barStart + pos;
        const double phase = phaseOffset + (pos / 4.0) * phaseSpan;
        const double desired = m.centre + bias + contour (type, phase);
        const double frac = pos - std::floor (pos);
        const bool last = (j + 1 == cell.size());
        const bool strong = frac < 1.0e-9 || len >= 0.75 || j == 0 || (last && endMode != EndNone);
        const Chord& c = m.chordFor (t, len);

        int p;
        if (strong)
            p = strongPitch (m, c, prev, last && endMode == EndStable ? desired - 2.0 : desired, maxLeap, last ? endMode : EndNone);
        else if (len <= 0.5 && m.r.chance (repeatProb))
            p = prev; // repeated syllable
        else
        {
            p = weakPitch (m, prev, desired, pent);
            // chromatic approach into the next strong note
            if (j + 1 < cell.size() && m.r.chance (chrom))
            {
                const double nfrac = cell[j + 1].first - std::floor (cell[j + 1].first);
                if (nfrac < 1.0e-9 || cell[j + 1].second >= 0.75)
                {
                    const Chord& nc = m.chordFor (barStart + cell[j + 1].first, cell[j + 1].second);
                    const int target = nearestChordTone (nc, (int) std::lround (desired), m.lo, m.hi);
                    if (std::abs (target - prev) <= 4) p = target - 1;
                }
            }
        }
        p = std::clamp (p, m.lo, m.hi);

        // never the same note three times in a row: move to the next chord tone in the contour direction
        if (out.size() >= 2 && p == out[out.size() - 1] && p == out[out.size() - 2])
        {
            const int dir = (desired >= p) ? 1 : -1;
            int q = p;
            for (int d = 1; d <= 7; ++d)
            {
                const int cand = p + dir * d;
                if (cand < m.lo || cand > m.hi) continue;
                const auto& scl = (pent ? m.pent : m.full).pitches;
                const bool ok = strong ? c.hasPc (cand)
                                       : (std::find (scl.begin(), scl.end(), cand) != scl.end() && ! isAvoidNote (pcMod (cand), c));
                if (ok) { q = cand; break; }
            }
            if (q == p) q = (pent ? m.pent : m.full).step (p, -dir);
            p = std::clamp (q, m.lo, m.hi);
        }
        out.push_back (p);
        prev = p;
    }
    return out;
}

// Re-use a bar of pitches on new chords: keep the shape, fix the strong notes
std::vector<int> refit (MelodyCtx& m, const Cell& cell, const std::vector<int>& src, double barStart, int shiftSteps, bool pent)
{
    const ScaleMap& sm = pent ? m.pent : m.full;
    std::vector<int> out;
    for (size_t j = 0; j < cell.size() && j < src.size(); ++j)
    {
        int p = shiftSteps != 0 ? sm.step (src[j], shiftSteps) : src[j];
        if (j > 0)
        {
            // keep the original interval shape: choose the octave closest to the intended move
            const int want = out.back() + (src[j] - src[j - 1]);
            while (p - want > 6) p -= 12;
            while (want - p > 6) p += 12;
        }
        while (p > m.hi + 2) p -= 12;
        while (p < m.lo - 2) p += 12;
        const double len = cell[j].second;
        const double frac = cell[j].first - std::floor (cell[j].first);
        const Chord& c = m.chordFor (barStart + cell[j].first, len);
        const bool strong = frac < 1.0e-9 || len >= 0.75;
        if ((strong && ! c.hasPc (p) && len >= 0.5) || isAvoidNote (pcMod (p), c))
            p = nearestChordTone (c, p, m.lo, m.hi);
        out.push_back (p);
    }
    return out;
}

void emit (Pattern& pat, const Cell& cell, const std::vector<int>& pitches, double barStart, double legato, int strongVel, int weakVel)
{
    for (size_t j = 0; j < cell.size() && j < pitches.size(); ++j)
    {
        const double pos = cell[j].first;
        const double frac = pos - std::floor (pos);
        NoteEvent e;
        e.pitch = pitches[j];
        e.start = barStart + pos;
        e.length = std::max (0.1, cell[j].second * legato);
        e.velocity = (frac < 1.0e-9 || cell[j].second >= 0.75) ? strongVel : weakVel;
        if (j == 0) e.velocity += 4;
        pat.melody.push_back (e);
    }
}

void toplineMelody (const Settings& s, const StyleProfile& st, Pattern& pat, MelodyCtx& m)
{
    const int nPh = std::max (1, s.bars / 2);
    std::vector<int> labels; // 0 = A, 1 = A', 2 = B
    if (nPh == 1)      labels = { 0 };
    else if (nPh == 2) labels = { 0, 1 };
    else               labels = { 0, 1, 2, 1 };

    const auto& calls = toplineCallCells();
    const auto& ends = toplineEndCells();
    const int callA = pickCell (calls, s.density, m.r);
    const int endA = pickCell (ends, s.density, m.r);
    const int endA2 = pickCell (ends, s.density, m.r, endA);
    const int callB = pickCell (calls, std::min (1.0, s.density + 0.2), m.r, callA);
    const int endB = pickCell (ends, s.density, m.r, endA);
    const int typeA = m.r.chance (0.55) ? 1 : 0;

    std::vector<int> bar1A;
    int prev = m.centre;
    for (int ph = 0; ph < nPh; ++ph)
    {
        const int label = labels[(size_t) ph];
        const double bar1 = ph * 8.0, bar2 = bar1 + 4.0;
        const bool final = (ph == nPh - 1);
        const int type = (label == 2) ? 2 : typeA;
        const double bias = (label == 2) ? 3.0 : 0.0;

        const Cell& c1 = calls[(size_t) (label == 2 ? callB : callA)];
        const Cell& c2 = ends[(size_t) (label == 0 ? endA : (label == 2 ? endB : endA2))];

        std::vector<int> p1;
        if (label == 1 && ! bar1A.empty())
            p1 = refit (m, c1, bar1A, bar1, 0, true); // the hook comes back
        else
            p1 = genCellPitches (m, c1, bar1, 0.0, 0.5, type, bias, EndNone, prev, true, 7, 0.18, st.chrom * 0.4);
        if (label == 0) bar1A = p1;
        if (! p1.empty()) prev = p1.back();

        const int endMode = (final || label == 1) ? EndStable : EndOpen;
        auto p2 = genCellPitches (m, c2, bar2, 0.5, 0.5, type, bias, endMode, prev, true, 7, 0.15, st.chrom * 0.4);

        emit (pat, c1, p1, bar1, 0.92, 96, 82);
        emit (pat, c2, p2, bar2, 0.92, 94, 80);
    }

    // pick-up notes leading into a phrase, when there is room before it
    std::vector<NoteEvent> pickups;
    const double L = pat.lengthBeats;
    for (int ph = 0; ph < nPh; ++ph)
    {
        const double P = ph * 8.0;
        double wStart = P - 0.6, wEnd = P;
        if (wStart < 0) { wStart += L; wEnd += L; }
        bool free = true, hasFirst = false;
        int first = m.centre;
        double firstStart = 1e9;
        for (const auto& n : pat.melody)
        {
            if (n.start < wEnd && n.start + n.length > wStart) free = false;
            if (n.start >= P && n.start < P + 2.0 && n.start < firstStart) { firstStart = n.start; first = n.pitch; hasFirst = true; }
        }
        if (! free || ! hasFirst || ! m.r.chance (0.35 + 0.4 * s.density)) continue;
        const int dir = m.r.chance (0.6) ? -1 : 1;
        const int p2 = m.pent.step (first, dir);
        const int p1 = m.pent.step (p2, dir);
        const double t2 = std::fmod (P - 0.25 + L, L), t1 = std::fmod (P - 0.5 + L, L);
        pickups.push_back ({ std::clamp (p1, m.lo, m.hi), t1, 0.22, 78 });
        pickups.push_back ({ std::clamp (p2, m.lo, m.hi), t2, 0.22, 82 });
    }
    pat.melody.insert (pat.melody.end(), pickups.begin(), pickups.end());
}

void leadMelody (const Settings& s, const StyleProfile& st, Pattern& pat, MelodyCtx& m)
{
    const auto& cells = leadCells();
    const auto& ends = toplineEndCells();
    const int motif = pickCell (cells, s.density, m.r);
    const int endC = pickCell (ends, s.density, m.r);
    const int endC2 = pickCell (ends, s.density, m.r, endC);
    static const int shifts[] = { -2, -1, 1, 2, 3 };
    const int seq1 = shifts[m.r.range (5)];
    int seq2 = shifts[m.r.range (5)];
    if (seq2 == seq1) seq2 = -seq1;

    // bar labels: 0 motif, 1 sequence, 2 sequence-2, 3 ending, 4 final ending
    std::vector<int> plan;
    if (s.bars == 2)      plan = { 0, 4 };
    else if (s.bars == 4) plan = { 0, 1, 0, 4 };
    else                  plan = { 0, 1, 0, 3, 0, 2, 0, 4 };

    std::vector<int> motifPitches;
    int prev = m.centre;
    const int type = m.r.chance (0.5) ? 0 : 2;
    for (int b = 0; b < (int) plan.size(); ++b)
    {
        const double bs = b * 4.0;
        const int lab = plan[(size_t) b];
        if (lab == 3 || lab == 4)
        {
            const Cell& c = ends[(size_t) (lab == 4 ? endC2 : endC)];
            auto p = genCellPitches (m, c, bs, 0.6, 0.4, 1, 0.0, lab == 4 ? EndStable : EndOpen, prev, false, 9, 0.1, st.chrom * 0.6);
            emit (pat, c, p, bs, 0.85, 96, 80);
            continue;
        }
        const Cell& c = cells[(size_t) motif];
        std::vector<int> p;
        if (motifPitches.empty())
        {
            p = genCellPitches (m, c, bs, 0.0, 1.0, type, 0.0, EndNone, prev, false, 9, 0.12, st.chrom * 0.6);
            motifPitches = p;
        }
        else
            p = refit (m, c, motifPitches, bs, lab == 0 ? 0 : (lab == 1 ? seq1 : seq2), false);
        if (! p.empty()) prev = p.back();
        emit (pat, c, p, bs, 0.85, 98, 82);
    }
}

void riffMelody (const Settings& s, const StyleProfile&, Pattern& pat, MelodyCtx& m)
{
    const auto& rhythms = riffRhythms();
    const int rid = pickCell (rhythms, s.density, m.r);
    static const std::vector<std::vector<int>> patterns = {
        { 0, 1, 2, 3 }, { 0, 2, 1, 3 }, { 0, 1, 2, 1 }, { 2, 1, 0, 1 }, { 0, 3, 2, 1 },
        { 0, 1, 2, 3, 4, 3, 2, 1 }, { 0, 0, 2, 1 }, { 0, 2, 4, 2 }, { 3, 2, 0, 2 }
    };
    const auto& pt = patterns[(size_t) m.r.range ((int) patterns.size())];
    const Cell& cell = rhythms[(size_t) rid];

    for (int b = 0; b < s.bars; ++b)
    {
        const double bs = b * 4.0;
        const bool fill = (b % 4 == 3);
        for (size_t j = 0; j < cell.size(); ++j)
        {
            const double t = bs + cell[j].first;
            const Chord& c = m.chordAt (t);
            std::vector<int> tones;
            for (int p = m.centre - 6; p <= m.centre + 14 && tones.size() < 8; ++p)
                if (c.hasPc (p)) tones.push_back (p);
            if (tones.empty()) continue;
            size_t idx = (size_t) pt[j % pt.size()];
            if (fill && j >= cell.size() / 2) idx = (size_t) pt[(pt.size() - 1 - j % pt.size())] + 1; // variation at the end of each 4 bars
            NoteEvent e;
            e.pitch = tones[idx % tones.size()];
            e.start = t;
            e.length = std::max (0.1, cell[j].second * 0.8);
            const double frac = cell[j].first - std::floor (cell[j].first);
            e.velocity = (j == 0) ? 98 : (frac < 1.0e-9 ? 88 : 74);
            pat.melody.push_back (e);
        }
    }
}

void generateMelody (const Settings& s, const StyleProfile& st, Pattern& pat, Rng& rm)
{
    const auto& sc = scaleIntervals (s.scale);
    const std::vector<int> pentIvs = (sc[2] == 3) ? std::vector<int> { sc[0], sc[2], sc[3], sc[4], sc[6] }
                                                  : std::vector<int> { sc[0], sc[1], sc[2], sc[4], sc[5] };
    const int centre = 12 * (s.melodyOctave + 1) + 4; // octave 5 -> E5
    const int range = (s.melodyMode == MelodyLead) ? 10 : 8;

    MelodyCtx m { pat, ScaleMap (s.key, s.scale), ScaleMap (s.key, pentIvs), centre, centre - range, centre + range, rm };

    if (s.melodyMode == MelodyLead)      leadMelody (s, st, pat, m);
    else if (s.melodyMode == MelodyRiff) riffMelody (s, st, pat, m);
    else                                 toplineMelody (s, st, pat, m);

    std::sort (pat.melody.begin(), pat.melody.end(), [] (const NoteEvent& a, const NoteEvent& b) { return a.start < b.start; });

    // a held note must never rub against the chord under it
    for (auto& e : pat.melody)
    {
        if (e.length < 0.4) continue;
        const Chord& a = m.chordAt (e.start);
        const Chord& b = m.chordAt (e.start + std::min (e.length, 0.6));
        const Chord& main = (e.length > 0.6 && &a != &b) ? b : a;
        if (isAvoidNote (pcMod (e.pitch), a) || isAvoidNote (pcMod (e.pitch), b))
        {
            int fixed = -1;
            for (int d = 0; d < 12 && fixed < 0; ++d)
                for (int p : { e.pitch - d, e.pitch + d })
                    if (p >= m.lo && p <= m.hi && main.hasPc (p)
                        && ! isAvoidNote (pcMod (p), a) && ! isAvoidNote (pcMod (p), b)) { fixed = p; break; }
            e.pitch = fixed >= 0 ? fixed : nearestChordTone (main, e.pitch, m.lo, m.hi);
        }
    }
}
} // namespace

//==============================================================================
const char* styleName (int s)       { return profile (s).name; }
int styleDefaultScale (int s)       { return profile (s).defaultScale; }

const char* chordRateName (int r)
{
    static const char* n[] = { "1 / bar", "2 / bar", "Mixed" };
    return n[std::clamp (r, 0, 2)];
}

const char* chordRhythmName (int r)
{
    static const char* n[] = { "Auto", "Sustain", "Push", "Pulse", "Comp" };
    return n[std::clamp (r, 0, 4)];
}

//==============================================================================
Pattern generate (const Settings& in)
{
    Settings s = in;
    s.bars = (s.bars <= 2 ? 2 : (s.bars <= 4 ? 4 : 8));
    s.complexity = std::clamp (s.complexity, 0.0, 1.0);
    s.density = std::clamp (s.density, 0.0, 1.0);
    s.swing = std::clamp (s.swing, 0.0, 1.0);
    s.humanize = std::clamp (s.humanize, 0.0, 1.0);
    s.key = pcMod (s.key);

    const auto& st = profile (s.style);
    const double k = s.complexity;

    // Separate streams so that turning a knob changes only what it should.
    Rng rc ((uint64_t) s.chordSeed * 7919ULL + (uint64_t) s.style * 131ULL);   // progression
    Rng rv ((uint64_t) s.chordSeed * 104729ULL + 77ULL);                       // voicing / rhythm
    Rng rm ((uint64_t) s.melodySeed * 15485863ULL + 3ULL);                     // melody
    Rng rh ((uint64_t) s.humanizeSeed * 32452843ULL + 11ULL);                 // humanize (own dice)

    Pattern pat;
    pat.lengthBeats = s.bars * 4.0;
    pat.useFlats = keyUsesFlats (s.key, s.scale);
    pat.keyName = pitchName (s.key, pat.useFlats) + " " + scaleName (s.scale);

    //==========================================================================
    // 1. Degrees
    const int slotsPerBar = (s.chordRate == TwoPerBar) ? 2 : 1;
    const int nSlots = s.bars * slotsPerBar;
    const double slotLen = 4.0 / slotsPerBar;

    const int tA = rc.range ((int) st.progs.size());
    const int tB = rc.range ((int) st.progs.size());
    const bool useB = rc.chance (0.45);
    const double uTurn = rc.uniform();

    std::vector<RawSlot> slots;
    for (int i = 0; i < nSlots; ++i)
    {
        const auto& t = (((i / 4) % 2 == 1) && useB) ? st.progs[(size_t) tB] : st.progs[(size_t) tA];
        slots.push_back ({ i * slotLen, slotLen, t[(size_t) (i % 4)] - 1, {} });
    }
    if (nSlots >= 8 && ! useB && uTurn < 0.5)
        slots.back().degree = 4; // turnaround on V

    // Mixed rate: some bars get a second, approaching chord
    if (s.chordRate == Mixed)
    {
        std::vector<RawSlot> mixed;
        for (int i = 0; i < (int) slots.size(); ++i)
        {
            const double u = rc.uniform(), v = rc.uniform();
            const auto& cur = slots[(size_t) i];
            const auto& nxt = slots[(size_t) ((i + 1) % slots.size())];
            if (i > 0 && u < 0.4 + 0.3 * k)
            {
                mixed.push_back ({ cur.start, 2.0, cur.degree, {} });
                int approach = (v < 0.5) ? (nxt.degree + 4) % 7 : (cur.degree + 1) % 7;
                if (approach == cur.degree || approach == nxt.degree) approach = (nxt.degree + 1) % 7;
                mixed.push_back ({ cur.start + 2.0, 2.0, approach, {} });
            }
            else
                mixed.push_back (cur);
        }
        slots = mixed;
    }

    // 2. Diatonic chords with extensions
    const double ce = 0.35 + 0.9 * k;
    for (auto& sl : slots)
    {
        const double u7 = rc.uniform(), u9 = rc.uniform(), u11 = rc.uniform(),
                     u13 = rc.uniform(), us = rc.uniform(), ua = rc.uniform();
        ExtensionChoice e;
        e.seventh    = u7 < std::min (1.0, st.p7 * ce);
        e.ninth      = e.seventh && u9 < st.p9 * ce;
        e.eleventh   = e.seventh && u11 < st.p11 * ce * k * 1.2;
        e.thirteenth = e.seventh && u13 < st.p13 * ce * k * 1.2;
        e.sus        = us < st.pSus * (0.4 + 0.6 * k);
        e.add9       = ua < st.pAdd9 * ce;
        sl.chord = diatonicChord (s.key, s.scale, sl.degree, e);
    }

    // 3. Substitutions (all gated by complexity)
    {
        std::vector<RawSlot> out;
        const int n = (int) slots.size();
        for (int i = 0; i < n; ++i)
        {
            RawSlot cur = slots[(size_t) i];
            const Chord& tgt = slots[(size_t) ((i + 1) % n)].chord;
            double u[8];
            for (double& x : u) x = rc.uniform();

            const int curRel = pcMod (cur.chord.root - s.key);
            const int tgtRel = pcMod (tgt.root - s.key);
            const bool tgtOk = ! tgt.isDiminished() && tgt.root != cur.chord.root;
            const bool full = cur.length >= 4.0;

            if (i == 0) { out.push_back (cur); continue; } // keep the home chord

            if (full && tgtOk && u[0] < st.iiV * k * 0.8)
            {
                // ii - V into the next chord
                Chord ii = (tgt.isMinor()) ? makeChord (tgt.root + 2, { 0, 3, 6, 10 })
                                           : makeChord (tgt.root + 2, k > 0.4 ? std::vector<int> { 0, 3, 7, 10, 14 }
                                                                               : std::vector<int> { 0, 3, 7, 10 });
                out.push_back ({ cur.start, 2.0, -1, ii });
                out.push_back ({ cur.start + 2.0, 2.0, -1, dominantOf (tgt, u[1]) });
                continue;
            }
            if (tgtRel == 0 && curRel == 7 && u[2] < st.backdoor * k)
            {
                cur.chord = makeChord (s.key + 10, { 0, 4, 7, 10, 14 }); // backdoor bVII9
            }
            else if (tgtOk && ! cur.chord.isDominant() && u[3] < st.secDom * k)
            {
                cur.chord = dominantOf (tgt, u[4]);
                if (u[5] < st.tritone * k)
                    cur.chord = makeChord (cur.chord.root + 6, { 0, 4, 7, 10, 14 }); // tritone sub
            }
            else if (cur.chord.isDominant() && u[5] < st.tritone * k)
            {
                cur.chord = makeChord (cur.chord.root + 6, { 0, 4, 7, 10, 14 });
            }
            else if (curRel == 5 && cur.chord.has (4) && u[6] < st.borrow * k)
            {
                Chord minorIv = makeChord (cur.chord.root, u[1] < 0.5 ? std::vector<int> { 0, 3, 7, 9 }
                                                                       : std::vector<int> { 0, 3, 7, 10, 14 });
                if (full)
                {
                    out.push_back ({ cur.start, 2.0, -1, cur.chord });
                    out.push_back ({ cur.start + 2.0, 2.0, -1, minorIv });
                    continue;
                }
                cur.chord = minorIv;
            }
            else if (full && pcMod (tgt.root - cur.chord.root) == 2 && u[7] < st.passDim * k)
            {
                out.push_back ({ cur.start, 2.0, -1, cur.chord });
                out.push_back ({ cur.start + 2.0, 2.0, -1, makeChord (cur.chord.root + 1, { 0, 3, 6, 9 }) });
                continue;
            }
            out.push_back (cur);
        }
        slots = out;
    }

    // 3b. Hand-picked chords (diatonic / borrowed first, then the ones that depend on the next chord)
    for (int pass = 0; pass < 2; ++pass)
        for (const auto& ov : s.overrides)
        {
            const bool dependsOnNext = (ov.kind == OverrideSecondaryDominant || ov.kind == OverrideTritoneSub);
            if (dependsOnNext != (pass == 1)) continue;
            for (size_t i = 0; i < slots.size(); ++i)
                if (std::abs (slots[i].start - ov.start) < 1.0e-6)
                {
                    slots[i].chord = buildOverride (s, ov, slots[(i + 1) % slots.size()].chord);
                    slots[i].edited = true;
                }
        }

    for (auto& sl : slots)
        pat.chords.push_back ({ sl.start, sl.length, sl.chord, sl.chord.name (pat.useFlats), sl.edited });

    //==========================================================================
    // 4. Chord rhythm (hits)
    const int rhythm = (s.chordRhythm == RhythmAuto) ? st.rhythm : s.chordRhythm;
    struct Hit { double start, len; int slot; };
    std::vector<Hit> hits;

    static const std::vector<std::vector<std::pair<double, double>>> compPatterns = {
        { { 0.0, 1.4 }, { 1.5, 0.4 }, { 2.5, 1.3 } },              // charleston-ish
        { { 0.0, 0.4 }, { 1.5, 1.0 }, { 3.0, 0.9 } },
        { { 0.5, 0.9 }, { 2.5, 1.4 } },                            // off-beat
        { { 0.0, 0.9 }, { 1.5, 0.4 }, { 2.5, 0.4 }, { 3.0, 0.9 } } // bossa
    };
    const int compId = (s.style == Bossa) ? 3 : rv.range (3);

    for (int i = 0; i < (int) pat.chords.size(); ++i)
    {
        const auto& sl = pat.chords[(size_t) i];
        const double end = sl.start + sl.length;

        if (rhythm == RhythmPulse)
        {
            // 3-3-2 pulse
            const double pts[] = { 0.0, 1.5, 3.0 };
            bool hasStart = false;
            for (double bar = std::floor (sl.start / 4.0) * 4.0; bar < end; bar += 4.0)
                for (double p : pts)
                {
                    double t = bar + p;
                    if (t >= sl.start && t < end)
                    {
                        hits.push_back ({ t, 1.3, i });
                        if (t == sl.start) hasStart = true;
                    }
                }
            if (! hasStart) hits.push_back ({ sl.start, 1.0, i }); // the chord change must be heard
        }
        else if (rhythm == RhythmComp)
        {
            bool hasStart = false;
            for (double bar = std::floor (sl.start / 4.0) * 4.0; bar < end; bar += 4.0)
                for (auto& p : compPatterns[(size_t) compId])
                {
                    double t = bar + p.first;
                    if (t >= sl.start && t < end)
                    {
                        hits.push_back ({ t, p.second, i });
                        if (t == sl.start) hasStart = true;
                    }
                }
            if (! hasStart && compId != 2) hits.push_back ({ sl.start, 0.9, i });
        }
        else
        {
            hits.push_back ({ sl.start, sl.length, i });
        }
    }
    std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.start < b.start; });

    // Push: anticipate chord changes by an 8th (or a 16th on fast changes)
    std::vector<double> slotStart (pat.chords.size());
    for (size_t i = 0; i < pat.chords.size(); ++i) slotStart[i] = pat.chords[i].start;
    if (rhythm == RhythmPush)
    {
        for (size_t i = 1; i < pat.chords.size(); ++i)
        {
            const double u = rv.uniform();
            if (u > 0.75) continue;
            const double push = pat.chords[i].length >= 4.0 ? 0.5 : 0.25;
            slotStart[i] -= push;
            for (auto& h : hits)
                if (h.slot == (int) i && h.start == pat.chords[i].start)
                {
                    h.start -= push;
                    h.len += push;
                }
        }
    }
    // trim overlaps
    for (size_t i = 0; i + 1 < hits.size(); ++i)
        hits[i].len = std::min (hits[i].len, hits[i + 1].start - hits[i].start);
    if (! hits.empty())
        hits.back().len = std::min (hits.back().len, pat.lengthBeats - hits.back().start);

    //==========================================================================
    // 5. Voicings + bass
    std::vector<std::vector<int>> slotVoicing (pat.chords.size());
    std::vector<int> slotBass (pat.chords.size(), 40);
    {
        std::vector<int> prev;
        int prevBass = -1;
        for (size_t i = 0; i < pat.chords.size(); ++i)
        {
            const Chord& c = pat.chords[i].chord;
            auto pcs = upperStructure (c, s.bass);
            auto cands = candidateVoicings (pcs, 46, 70);
            double best = 1e9;
            std::vector<int> bestV;
            const int m = (int) pcs.size();
            for (size_t ci = 0; ci < cands.size(); ++ci)
            {
                int variant = (m >= 4) ? (int) (ci % 3) : (m >= 3 ? (int) (ci % 2) * 2 : 0);
                double cost = voicingCost (cands[ci], prev, st, variant, s.bass) + rv.uniform() * 0.4;
                if (cost < best) { best = cost; bestV = cands[ci]; }
            }
            slotVoicing[i] = bestV;
            prev = bestV;

            int target = prevBass < 0 ? 40 : prevBass;
            int bestB = 40, bestD = 99;
            for (int p = 33; p <= 47; ++p)
                if (pcMod (p) == c.root && std::abs (p - target) < bestD) { bestD = std::abs (p - target); bestB = p; }
            slotBass[i] = bestB;
            prevBass = bestB;
        }
    }

    for (const auto& h : hits)
    {
        const auto& v = slotVoicing[(size_t) h.slot];
        const bool downbeat = std::fmod (h.start + 0.5, 4.0) < 0.6;
        const int baseVel = 76 + (downbeat ? 6 : 0);
        for (size_t n = 0; n < v.size(); ++n)
        {
            NoteEvent e;
            e.pitch = v[n];
            e.start = h.start;
            e.length = std::max (0.1, h.len * 0.97);
            e.velocity = baseVel + (n + 1 == v.size() ? 6 : 0);
            pat.chordNotes.push_back (e);
        }
    }

    if (s.bass)
    {
        for (size_t i = 0; i < pat.chords.size(); ++i)
        {
            const double start = std::max (0.0, slotStart[i]);
            const double end = (i + 1 < pat.chords.size()) ? slotStart[i + 1] : pat.lengthBeats;
            if (rhythm == RhythmPulse)
            {
                for (const auto& h : hits)
                    if (h.slot == (int) i)
                        pat.bassNotes.push_back ({ slotBass[i], h.start, std::max (0.1, h.len * 0.9), 92 });
            }
            else
            {
                pat.bassNotes.push_back ({ slotBass[i], start, std::max (0.1, (end - start) * 0.96), 90 });
                if (s.style == Gospel) // octave doubling
                    pat.bassNotes.push_back ({ slotBass[i] + 12, start, std::max (0.1, (end - start) * 0.96), 70 });
            }
        }
    }

    //==========================================================================
    // 6. Melody
    generateMelody (s, st, pat, rm);

    //==========================================================================
    // 7. Feel (swing + humanize)
    applyFeel (pat.chordNotes, s.swing, s.humanize, { 0.030, 0.010, 0.045, 16.0, 0.05 }, rh);
    applyFeel (pat.bassNotes,  s.swing, s.humanize, { 0.020, 0.010, 0.000, 10.0, 0.05 }, rh);
    applyFeel (pat.melody,     s.swing, s.humanize, { 0.025, 0.035, 0.000, 18.0, 0.10 }, rh);

    // keep the melody strictly monophonic
    for (size_t i = 0; i + 1 < pat.melody.size(); ++i)
        pat.melody[i].length = std::max (0.06, std::min (pat.melody[i].length, pat.melody[i + 1].start - pat.melody[i].start - 0.02));

    auto clampEnd = [&] (std::vector<NoteEvent>& ev) {
        for (auto& e : ev)
            e.length = std::max (0.06, std::min (e.length, pat.lengthBeats - e.start - 0.01));
    };
    clampEnd (pat.chordNotes);
    clampEnd (pat.bassNotes);
    clampEnd (pat.melody);

    return pat;
}
const char* melodyModeName (int m)
{
    static const char* n[] = { "Topline", "Lead", "Riff" };
    return n[std::clamp (m, 0, 2)];
}

static std::string roman (int degree, const Chord& c, int keyPc)
{
    static const char* R[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    static const int majorIvs[] = { 0, 2, 4, 5, 7, 9, 11 };
    std::string r = R[std::clamp (degree, 0, 6)];
    if (c.has (3) && ! c.has (4))
        for (auto& ch : r) ch = (char) std::tolower ((unsigned char) ch);
    const int diff = pcMod (pcMod (c.root - keyPc) - majorIvs[std::clamp (degree, 0, 6)] + 6) - 6;
    if (diff == -1) r = "b" + r;
    if (diff == 1)  r = "#" + r;
    if (c.isDiminished()) r += "\xc2\xb0";
    return r;
}

std::vector<ChordOption> chordOptions (const Settings& s, const Pattern& p, int slotIndex)
{
    std::vector<ChordOption> out;
    if (slotIndex < 0 || slotIndex >= (int) p.chords.size()) return out;
    const double start = p.chords[(size_t) slotIndex].start;
    const Chord& next = p.chords[(size_t) ((slotIndex + 1) % (int) p.chords.size())].chord;
    const bool flats = p.useFlats;

    auto addFamily = [&] (const std::string& group, int kind, int scale)
    {
        for (int d = 0; d < 7; ++d)
        {
            const Chord base = diatonicChord (s.key, scale, d, extFromVariant (0));
            const std::string sub = group + "|" + roman (d, base, s.key) + "   " + base.name (flats);
            std::vector<std::string> seen;
            for (int v : { 0, 1, 2, 3, 4 })
            {
                ChordOverride ov { start, kind, d, v };
                const Chord c = buildOverride (s, ov, next);
                const std::string name = c.name (flats);
                if (std::find (seen.begin(), seen.end(), name) != seen.end()) continue;
                seen.push_back (name);
                out.push_back ({ sub, name, ov });
            }
        }
    };

    addFamily ("In key", OverrideDiatonic, s.scale);
    addFamily (scaleIsMinorish (s.scale) ? "Borrowed (major)" : "Borrowed (minor)", OverrideBorrowed,
               scaleIsMinorish (s.scale) ? Major : Minor);

    const std::string nextName = next.name (flats);
    for (int v : { 0, 1, 2 })
    {
        ChordOverride ov { start, OverrideSecondaryDominant, 0, v };
        out.push_back ({ "Colour", buildOverride (s, ov, next).name (flats) + "   (V of " + nextName + ")", ov });
    }
    ChordOverride tri { start, OverrideTritoneSub, 0, 0 };
    out.push_back ({ "Colour", buildOverride (s, tri, next).name (flats) + "   (tritone sub into " + nextName + ")", tri });
    return out;
}
} // namespace nocturne

