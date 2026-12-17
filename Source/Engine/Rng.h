#pragma once
#include <cstdint>
#include <vector>

namespace nocturne
{
// Small deterministic RNG (xorshift64*). Same seed => same result on every platform,
// which std::distributions don't guarantee.
class Rng
{
public:
    explicit Rng (uint64_t seed)
    {
        state = seed * 0x9E3779B97F4A7C15ULL + 0x2545F4914F6CDD1DULL;
        if (state == 0) state = 1;
        for (int i = 0; i < 4; ++i) next();
    }

    uint64_t next()
    {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return state * 0x2545F4914F6CDD1DULL;
    }

    double uniform()                  { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }
    double uniform (double a, double b) { return a + (b - a) * uniform(); }
    int range (int n)                 { return n <= 0 ? 0 : (int) (uniform() * n) % n; }
    int range (int lo, int hi)        { return lo + range (hi - lo + 1); } // inclusive
    bool chance (double p)            { return uniform() < p; }
    double bipolar()                  { return uniform() * 2.0 - 1.0; }

    int weighted (const std::vector<double>& w)
    {
        double total = 0;
        for (auto x : w) total += (x > 0 ? x : 0);
        if (total <= 0) return range ((int) w.size());
        double r = uniform() * total;
        for (size_t i = 0; i < w.size(); ++i)
        {
            if (w[i] <= 0) continue;
            r -= w[i];
            if (r < 0) return (int) i;
        }
        return (int) w.size() - 1;
    }

private:
    uint64_t state;
};
} // namespace nocturne
