#include "Routing.h"

namespace ta
{
RoutingGraph RoutingGraph::build (const float* v, const bool* active)
{
    RoutingGraph g; const int mode = (int) v[P::RouteMode];
    if (mode == 0 || mode == 2) { for (auto& x : g.in) x = 1; g.split = mode == 2; }
    else if (mode == 1)
    {
        static const int perm[6][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 } };
        int prev = -1;
        for (int i = 0; i < 3; ++i)
        {
            const int e = perm[(int) v[P::SerialOrder]][i]; g.order[i] = e; if (! active[e]) continue;
            if (prev < 0) g.in[e] = 1; else g.edge[prev][e] = 1;
            prev = e;
        }
    }
    else
    {
        static const int ids[6][3] = { { P::SAD, 0, 1 }, { P::SAX, 0, 2 }, { P::SDA, 1, 0 }, { P::SDX, 1, 2 }, { P::SXA, 2, 0 }, { P::SXD, 2, 1 } };
        for (int e = 0; e < 3; ++e) g.in[e] = v[P::SInA + e] * 0.01;
        bool reach[3][3] {};
        for (auto& id : ids)
        {
            const double a = v[id[0]] * 0.01; const int f = id[1], t = id[2]; if (a < 0.001) continue;
            if (reach[t][f]) { g.rejected[f][t] = true; continue; }             // would create a loop between engines
            g.edge[f][t] = a; reach[f][t] = true;
            for (int k = 0; k < 3; ++k) for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) reach[i][j] |= reach[i][k] && reach[k][j];
        }
        std::sort (g.order, g.order + 3, [&] (int a, int b) {
            const auto depth = [&] (int e) { int d = 0; for (int i = 0; i < 3; ++i) d += reach[i][e]; return d; };
            const int da = depth (a), db = depth (b); return da != db ? da < db : a < b; });
    }
    return g;
}
bool RoutingGraph::sameTopology (const RoutingGraph& o) const
{
    if (split != o.split) return false;
    for (int i = 0; i < 3; ++i) { if (order[i] != o.order[i]) return false; for (int j = 0; j < 3; ++j) if ((edge[i][j] > 0) != (o.edge[i][j] > 0)) return false; }
    return true;
}

void Crossover::prepare (double sampleRate) { fs = sampleRate; slope = -1; for (int c = 0; c < 2; ++c) for (auto* x : { &lo[c], &hi[c], &lo2[c], &hi2[c] }) for (auto& b : x->b) b.reset(); }
void Crossover::update (const float* v)
{
    const int sl = (int) v[P::XSlope], ph = (int) v[P::XPhase]; const float a = v[P::XLow], b = std::max (v[P::XHigh], a * 1.2f);
    if (sl != slope || a != fl || b != fh)
    {
        slope = sl; fl = a; fh = b; n = sl == 0 ? 1 : sl == 1 ? 2 : 4;
        static const double q[3][4] = { { 0.5, 0, 0, 0 }, { 0.7071, 0.7071, 0, 0 }, { 0.5412, 1.3066, 0.5412, 1.3066 } };
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i)
        { lo[c].b[i].set (Biquad::LP, a, q[sl][i], 0, fs); hi[c].b[i].set (Biquad::HP, a, q[sl][i], 0, fs); lo2[c].b[i].set (Biquad::LP, b, q[sl][i], 0, fs); hi2[c].b[i].set (Biquad::HP, b, q[sl][i], 0, fs); }
    }
    const double inv = sl == 0 ? -1 : 1;                 // LR12 needs alternating polarity to sum flat
    sgn[0] = 1; sgn[1] = inv * (ph == 1 ? -1 : 1); sgn[2] = ph == 2 ? -1 : 1;
}
void Crossover::process (double l, double r, double (&band)[3][2])
{
    const double x[2] = { l, r };
    for (int c = 0; c < 2; ++c)
    { band[0][c] = lo[c].run (x[c], n); const double h = hi[c].run (x[c], n); band[1][c] = sgn[1] * lo2[c].run (h, n); band[2][c] = sgn[2] * hi2[c].run (h, n); }
}
} // namespace ta
