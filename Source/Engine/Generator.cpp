#include "Generator.h"
#include "Rng.h"
#include <algorithm>
#include <cmath>
#include <map>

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
struct Onset
{
    double pos, len;
    bool strong;
};

std::vector<Onset> makeBarRhythm (Rng& r, double density, double sync, bool ending, bool startRest)
{
    int n = (int) std::lround (1.0 + density * 6.0 + r.bipolar() * 1.0);
    n = std::clamp (n, 1, 10);
    if (ending) n = std::max (1, (int) std::lround (n * 0.6));

    std::vector<double> w (16);
    for (int i = 0; i < 16; ++i)
    {
        const double pos = i * 0.25;
        if (i % 4 == 0)      w[(size_t) i] = (i == 0 ? 0.9 - sync * 0.4 : 1.0);
        else if (i % 2 == 0) w[(size_t) i] = 0.55 + sync * 0.25;
        else                 w[(size_t) i] = 0.12 + sync * 0.6 * (0.3 + density);
        if (ending && pos > 2.5) w[(size_t) i] = 0;
        if (startRest && i == 0) w[(size_t) i] = 0;
    }

    std::vector<double> pos;
    for (int k = 0; k < n; ++k)
    {
        bool any = false;
        for (double x : w) any = any || x > 0;
        if (! any) break;
        int idx = r.weighted (w);
        pos.push_back (idx * 0.25);
        w[(size_t) idx] = 0;
        // neighbours get less likely, which avoids machine-gun 16ths
        if (idx > 0)  w[(size_t) idx - 1] *= 0.6;
        if (idx < 15) w[(size_t) idx + 1] *= 0.6;
    }
    std::sort (pos.begin(), pos.end());

    std::vector<Onset> out;
    for (size_t i = 0; i < pos.size(); ++i)
    {
        double next = (i + 1 < pos.size()) ? pos[i + 1] : 4.0;
        double len = next - pos[i];
        if (i + 1 == pos.size())
            len = ending ? std::max (0.5, 3.75 - pos[i]) : std::min (len, pos[i] < 3.0 ? 1.5 : 4.0 - pos[i]);
        const double frac = pos[i] - std::floor (pos[i]);
        const bool strong = (frac == 0.0 && (pos[i] == 0.0 || pos[i] == 2.0)) || len >= 0.75 || i == 0;
        out.push_back ({ pos[i], len, strong });
    }
    return out;
}

struct ScaleMap
{
    std::vector<int> pitches; // every MIDI pitch in the scale

    ScaleMap (int key, int scale)
    {
        const auto& sc = scaleIntervals (scale);
        for (int p = 0; p < 128; ++p)
            for (int iv : sc)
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

int pickChordTone (const Chord& c, int near, int dir, int lo, int hi, Rng& r, bool stable)
{
    const double target = near + dir * r.uniform (1.0, 4.0);
    std::vector<int> cands;
    std::vector<double> w;
    for (int p = lo; p <= hi; ++p)
    {
        if (! c.hasPc (p)) continue;
        int rel = pcMod (p - c.root);
        if (stable && ! (rel == 0 || rel == 3 || rel == 4 || rel == 7)) continue;
        double wt = std::exp (-std::abs (p - target) / 2.5) * std::max (0.05, toneWeight (c, p));
        if (p == near) wt *= 0.6;
        cands.push_back (p);
        w.push_back (wt);
    }
    if (cands.empty()) return std::clamp (near, lo, hi);
    return cands[(size_t) r.weighted (w)];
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

void applyFeel (std::vector<NoteEvent>& ev, double swing, double humanize, Rng& r)
{
    for (auto& e : ev)
    {
        const double frac = e.start - std::floor (e.start);
        if (std::abs (frac - 0.25) < 0.01 || std::abs (frac - 0.75) < 0.01)
        {
            const double d = swing * (1.0 / 12.0);
            e.start += d;
            e.length = std::max (0.06, e.length - d);
        }
        e.start += humanize * 0.02 * r.bipolar();
        e.length *= 1.0 + humanize * 0.05 * r.bipolar();
        e.velocity += (int) std::lround (humanize * 12.0 * r.bipolar());
        e.velocity = std::clamp (e.velocity, 1, 127);
        e.start = std::max (0.0, e.start);
    }
    std::sort (ev.begin(), ev.end(), [] (const NoteEvent& a, const NoteEvent& b) {
        return a.start < b.start || (a.start == b.start && a.pitch < b.pitch);
    });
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
    Rng rh ((uint64_t) s.melodySeed * 32452843ULL + (uint64_t) s.chordSeed);   // humanize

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

    for (auto& sl : slots)
        pat.chords.push_back ({ sl.start, sl.length, sl.chord, sl.chord.name (pat.useFlats) });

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
            e.start = h.start + (double) n * s.humanize * 0.015; // gentle roll / strum
            e.length = std::max (0.1, h.len * 0.97 - (double) n * s.humanize * 0.015);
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
    {
        const ScaleMap sm (s.key, s.scale);
        const int centre = 12 * (s.melodyOctave + 1) + 4; // e.g. octave 5 -> E5
        const int lo = centre - 9, hi = centre + 9;

        auto chordAt = [&] (double t) -> const Chord& {
            t = std::fmod (t, pat.lengthBeats);
            for (const auto& sl : pat.chords)
                if (t >= sl.start && t < sl.start + sl.length) return sl.chord;
            return pat.chords.back().chord;
        };

        // Bar plan: which rhythm each bar re-uses (repetition = hooks)
        std::vector<int> plan;
        if (s.bars == 2)      plan = { 0, 2 };
        else if (s.bars == 4) plan = { 0, 1, 0, 2 };
        else                  plan = { 0, 1, 0, 2, 0, 1, 3, 4 };

        std::map<int, std::vector<Onset>> rhythms;
        for (int id : plan)
            if (! rhythms.count (id))
            {
                const bool ending = (id == 2 || id == 4);
                const bool startRest = rm.chance (st.rest);
                rhythms[id] = makeBarRhythm (rm, s.density, st.sync, ending, startRest);
            }

        struct MotifNote { int scaleOffset; };
        std::map<int, std::vector<int>> motifs; // rhythm id -> scale offsets from first note
        std::map<int, int> motifFirst;          // rhythm id -> first pitch

        int prev = pickChordTone (chordAt (0), centre, 0, lo, hi, rm, false);
        int dir = rm.chance (0.5) ? 1 : -1;

        for (int b = 0; b < (int) plan.size(); ++b)
        {
            const int id = plan[(size_t) b];
            const auto& rhy = rhythms[id];
            const double barStart = b * 4.0;
            const bool lastBar = (b + 1 == (int) plan.size());
            std::vector<int> pitches (rhy.size(), -1);

            const bool repeat = motifs.count (id) && ! motifs[id].empty() && rm.chance (0.8);
            const double uDir = rm.uniform();
            dir = (uDir < 0.5) ? 1 : -1;
            if (prev > hi - 4) dir = -1;
            if (prev < lo + 4) dir = 1;

            if (repeat)
            {
                // Re-use the motif shape, re-fitted to the current chords
                const auto& shape = motifs[id];
                const Chord& c0 = chordAt (barStart + rhy[0].pos);
                int first = nearestChordTone (c0, motifFirst[id], lo, hi);
                int baseIdx = sm.indexOf (first);
                for (size_t j = 0; j < rhy.size() && j < shape.size(); ++j)
                {
                    int idx = baseIdx + shape[j];
                    if (j > 0 && rm.chance (0.18)) idx += rm.chance (0.5) ? 1 : -1; // small variation
                    int p = sm.pitches[(size_t) std::clamp (idx, 0, (int) sm.pitches.size() - 1)];
                    while (p > hi) p -= 12;
                    while (p < lo) p += 12;
                    const Chord& c = chordAt (barStart + rhy[j].pos);
                    if (rhy[j].strong && (isAvoidNote (pcMod (p), c) || rhy[j].len >= 1.0) && ! c.hasPc (p))
                        p = nearestChordTone (c, p, lo, hi);
                    pitches[j] = p;
                }
            }
            else
            {
                // Pass 1: strong notes = chord tones following a contour
                int near = prev;
                for (size_t j = 0; j < rhy.size(); ++j)
                {
                    if (! rhy[j].strong) continue;
                    double t = barStart + rhy[j].pos;
                    // anticipation: a long note just before a chord change takes the next chord
                    const Chord* c = &chordAt (t);
                    const Chord& after = chordAt (t + 0.5);
                    if (&after != c && rhy[j].len > 0.5) c = &after;
                    const bool stable = lastBar && j + 1 == rhy.size();
                    int p = pickChordTone (*c, near, dir, lo, hi, rm, stable);
                    pitches[j] = p;
                    near = p;
                    if (near > hi - 3) dir = -1;
                    if (near < lo + 3) dir = 1;
                }
                // Pass 2: weak notes walk toward the next strong note
                int last = prev;
                for (size_t j = 0; j < rhy.size(); ++j)
                {
                    if (pitches[j] >= 0) { last = pitches[j]; continue; }
                    int nextStrong = -1;
                    for (size_t q = j + 1; q < rhy.size(); ++q)
                        if (pitches[q] >= 0) { nextStrong = pitches[q]; break; }

                    int p;
                    const bool beforeStrong = (j + 1 < rhy.size() && pitches[j + 1] >= 0);
                    const double uc = rm.uniform(), un = rm.uniform(), ul = rm.uniform();
                    if (nextStrong >= 0 && beforeStrong && uc < st.chrom * (0.4 + k))
                    {
                        p = nextStrong + (un < 0.7 ? -1 : 1); // chromatic approach
                        if (p == last) p = sm.step (last, nextStrong > last ? 1 : -1);
                    }
                    else if (nextStrong >= 0)
                    {
                        int diff = nextStrong - last;
                        if (std::abs (diff) <= 1) p = sm.step (last, un < 0.5 ? 1 : -1);
                        else p = sm.step (last, (diff > 0 ? 1 : -1) * ((std::abs (diff) > 5 && ul < 0.4) ? 2 : 1));
                    }
                    else
                    {
                        p = (ul < 0.15) ? last : sm.step (last, dir * (un < 0.75 ? 1 : 2));
                    }
                    if (p > hi) p = sm.step (last, -1);
                    if (p < lo) p = sm.step (last, 1);
                    const Chord& c = chordAt (barStart + rhy[j].pos);
                    if (rhy[j].len >= 0.5 && isAvoidNote (pcMod (p), c))
                        p = sm.step (p, -1);
                    pitches[j] = p;
                    last = p;
                }
                // remember the shape for later repeats
                std::vector<int> shape;
                const int baseIdx = sm.indexOf (pitches[0]);
                for (int p : pitches) shape.push_back (sm.indexOf (p) - baseIdx);
                if (! motifs.count (id)) { motifs[id] = shape; motifFirst[id] = pitches[0]; }
            }

            for (size_t j = 0; j < rhy.size(); ++j)
            {
                if (pitches[j] < 0) continue;
                NoteEvent e;
                e.pitch = pitches[j];
                e.start = barStart + rhy[j].pos;
                e.length = std::max (0.12, rhy[j].len * 0.92);
                const double frac = rhy[j].pos - std::floor (rhy[j].pos);
                e.velocity = rhy[j].strong ? 96 : 80;
                if (frac == 0.25 || frac == 0.75) e.velocity -= 6;
                pat.melody.push_back (e);
                prev = pitches[j];
            }
        }

        // Clean-up: a held note must never rub against the chord it sits on
        // (pushed chords sound a little early, so check both sides of a change).
        for (auto& e : pat.melody)
        {
            if (e.length < 0.4) continue;
            const Chord& a = chordAt (e.start);
            const Chord& b = chordAt (e.start + std::min (e.length, 0.6));
            const Chord& main = (e.length > 0.6 && &a != &b) ? b : a;
            if (isAvoidNote (pcMod (e.pitch), a) || isAvoidNote (pcMod (e.pitch), b))
            {
                // prefer a tone of the main chord that is also fine over the other one
                int fixed = -1;
                for (int d = 0; d < 12 && fixed < 0; ++d)
                    for (int p : { e.pitch - d, e.pitch + d })
                        if (p >= lo && p <= hi && main.hasPc (p)
                            && ! isAvoidNote (pcMod (p), a) && ! isAvoidNote (pcMod (p), b)) { fixed = p; break; }
                e.pitch = fixed >= 0 ? fixed : nearestChordTone (main, e.pitch, lo, hi);
            }
        }
    }

    //==========================================================================
    // 7. Feel
    applyFeel (pat.chordNotes, s.swing, s.humanize * 0.6, rh);
    applyFeel (pat.bassNotes, s.swing, s.humanize * 0.5, rh);
    applyFeel (pat.melody, s.swing, s.humanize, rh);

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
} // namespace nocturne
