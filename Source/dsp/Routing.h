#pragma once
#include "Params.h"

namespace ta
{
/** Graph-based routing. Resolves the mode into send gains plus a processing order and refuses any edge that would close a cycle. */
struct RoutingGraph
{
    double in[3] {}, edge[3][3] {};       // edge[from][to]
    bool   split = false, rejected[3][3] {};
    int    order[3] = { 0, 1, 2 };

    static RoutingGraph build (const float* v, const bool* active);
    bool sameTopology (const RoutingGraph& o) const;
};

/** Three-band crossover, 12/24/48 dB per octave (Linkwitz-Riley). */
class Crossover
{
public:
    void prepare (double fs); void update (const float* v);
    void process (double l, double r, double (&band)[3][2]);
private:
    struct Chain { Biquad b[4]; double run (double x, int n) { for (int i = 0; i < n; ++i) x = b[i].process (x); return x; } };
    double fs = 48000; int n = 2, slope = -1; float fl = 0, fh = 0; double sgn[3] = { 1, 1, 1 }; Chain lo[2], hi[2], lo2[2], hi2[2];
};
} // namespace ta
