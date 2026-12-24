#include "Spectral.h"

namespace ta
{
void FFT::prepare (int o)
{
    maxOrd = o; const int n = 1 << o; c.resize ((size_t) n / 2); s.resize ((size_t) n / 2);
    for (int i = 0; i < n / 2; ++i) { c[(size_t) i] = (float) std::cos (2 * kPi * i / n); s[(size_t) i] = (float) -std::sin (2 * kPi * i / n); }
    rev.assign ((size_t) o + 1, {});
    for (int k = 1; k <= o; ++k)
    {
        rev[(size_t) k].resize ((size_t) 1 << k);
        for (int i = 0; i < (1 << k); ++i) { int r = 0; for (int b = 0; b < k; ++b) if (i & (1 << b)) r |= 1 << (k - 1 - b); rev[(size_t) k][(size_t) i] = r; }
    }
}
void FFT::run (float* a, float* b, int o, bool inv) const
{
    const int n = 1 << o; const int* rv = rev[(size_t) o].data();
    for (int i = 0; i < n; ++i) if (rv[i] > i) { std::swap (a[i], a[rv[i]]); std::swap (b[i], b[rv[i]]); }
    const float sg = inv ? -1.0f : 1.0f;
    for (int h = 1; h < n; h <<= 1)
    {
        const int st = (1 << maxOrd) / (h << 1);
        for (int i = 0; i < n; i += h << 1)
            for (int j = 0; j < h; ++j)
            {
                const float wr = c[(size_t) (j * st)], wi = sg * s[(size_t) (j * st)];
                const int x = i + j, y = x + h; const float tr = a[y] * wr - b[y] * wi, ti = a[y] * wi + b[y] * wr;
                a[y] = a[x] - tr; b[y] = b[x] - ti; a[x] += tr; b[x] += ti;
            }
    }
    if (inv) { const float k = 1.0f / (float) n; for (int i = 0; i < n; ++i) { a[i] *= k; b[i] *= k; } }
}

void Spectral::prepare (double sampleRate)
{
    fs = sampleRate; fft.prepare (kMaxOrder); sizeFade.prepare (fs, 30);
    for (int c2 = 0; c2 < 2; ++c2) { in[c2].assign (kMaxN, 0); out[c2].assign (kMaxN, 0); for (auto* v : { &S[c2], &F[c2], &B[c2], &T[c2], &last[c2], &acc[c2], &M[c2], &A[c2] }) v->assign (kMaxBins, 0); }
    win.assign (kMaxN, 0); re.assign (kMaxN, 0); im.assign (kMaxN, 0); cum.assign (kMaxBins + 1, 0);
    order = 0; update (p); reset();
}
void Spectral::reset()
{
    for (int c2 = 0; c2 < 2; ++c2) for (auto* v : { &in[c2], &out[c2], &S[c2], &F[c2], &B[c2], &last[c2], &acc[c2] }) std::fill (v->begin(), v->end(), 0.0f);
    pos = count = 0; rng.seed (0xBEEFu);
}
void Spectral::update (const SpectralParams& np)
{
    p = np;
    if (p.order != order)
    {
        if (order != 0) { sizeFade.request(); if (! sizeFade.ready()) return; sizeFade.done(); }
        order = p.order; N = 1 << order; hop = N / 4;
        for (int i = 0; i < N; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2 * kPi * i / N));
        reset();
    }
}

void Spectral::process (const double* inL, const double* inR, double* outL, double* outR, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const size_t q = (size_t) pos; const double g = sizeFade.next();
        in[0][q] = (float) inL[i]; in[1][q] = (float) inR[i];
        outL[i] = out[0][q] * g; outR[i] = out[1][q] * g; out[0][q] = out[1][q] = 0;
        pos = (pos + 1) & (N - 1);
        if (++count >= hop) { count = 0; frame(); }
    }
}

void Spectral::frame()
{
    ++frameNo;
    const int m = N - 1, bins = N / 2 + 1;
    for (int i = 0; i < N; ++i) { const size_t q = (size_t) ((pos + i) & m); re[(size_t) i] = in[0][q] * win[(size_t) i]; im[(size_t) i] = in[1][q] * win[(size_t) i]; }
    fft.run (re.data(), im.data(), order, false);

    const double ratio = std::pow (2.0, p.pitch / 12.0), shiftBins = p.shiftHz * N / fs, binHz = fs / N;
    const bool identity = ! p.freeze && std::abs (p.pitch) < 1e-3 && std::abs (p.shiftHz) < 0.05 && p.spread < 1e-3;
    const double dT = 0.05 * std::pow (400.0, p.decay);
    const float dk = p.decay < 0.005 ? 0.0f : (float) std::pow (10.0, -3.0 * hop / (dT * fs));
    const float fbk = (float) p.feedback, fin = (float) std::sqrt (1.0 - 0.9 * p.feedback);
    const double blur = clampd (p.blur + p.texture, 0, 1); const int bw = (int) (blur * blur * N / 48.0);
    const double w0 = 2 * kPi / N;

    for (int c = 0; c < 2; ++c)
    {
        auto &s = S[c], &f = F[c], &b = B[c], &ph = A[c], &mg = M[c];
        for (int k = 0; k < bins; ++k)
        {
            const size_t a = (size_t) k, y = (size_t) ((N - k) & m);
            const float xr = c == 0 ? 0.5f * (re[a] + re[y]) : 0.5f * (im[a] + im[y]), xi = c == 0 ? 0.5f * (im[a] - im[y]) : -0.5f * (re[a] - re[y]);
            mg[a] = std::sqrt (xr * xr + xi * xi); ph[a] = std::atan2 (xi, xr);
            double d = ph[a] - last[c][a] - w0 * k * hop; d -= 2 * kPi * std::round (d / (2 * kPi)); last[c][a] = ph[a];
            if (! p.freeze)
            {
                const float x = fin * mg[a] + fbk * b[a];
                if (x >= s[a] * dk) { s[a] = x; f[a] = (float) (w0 * k + d / hop); } else s[a] *= dk;     // spectral decay keeps the frequency of the ringing partial
            }
        }
    }
    for (int c = 0; c < 2; ++c)
    {
        auto &s = S[c], &f = F[c], &b = B[c], &t = T[c], &ac = acc[c];
        cum[0] = 0; for (int k = 0; k < bins; ++k) cum[(size_t) k + 1] = cum[(size_t) k] + (double) s[(size_t) k] * s[(size_t) k];
        const auto rms = [&] (int k, int w) { const int lo = std::max (0, k - w), hi = std::min (bins - 1, k + w); return std::sqrt (std::max (0.0, cum[(size_t) hi + 1] - cum[(size_t) lo]) / (hi - lo + 1)); };
        for (int k = 0; k < bins; ++k) b[(size_t) k] = bw > 0 ? (float) rms (k, bw) : s[(size_t) k];
        const uint32_t epoch = frameNo >> 4; const double dens = clampd (p.density, 0.02, 1), dg = 1.0 / std::sqrt (std::max (0.1, dens));
        for (int k = 0; k < bins; ++k)
        {
            double y = b[(size_t) k]; const double hz = k * binHz;
            if (p.harm > 0.001) { const double loc = rms (k, 10) + 1e-9; y *= std::pow (clampd (s[(size_t) k] / loc, 0.05, 3.0), 1.6 * p.harm); }
            if (dens < 0.999) y *= hash01 ((uint32_t) k * 2654435761u + epoch) < dens ? dg : 0.0;
            if (p.lo > 20.5) y /= 1.0 + std::pow (p.lo / (hz + 1.0), 4);
            if (p.hi < 19990) y /= 1.0 + std::pow (hz / p.hi, 6);
            t[(size_t) k] = (float) y;
        }
        for (int j = 0; j < bins; ++j)
        {
            double mag, phase;
            const size_t q = (size_t) j;
            if (identity)
            {
                mag = t[q]; phase = A[c][q] + (blur > 0 ? blur * kPi * rng.bi() : 0.0); ac[q] = (float) phase;
            }
            else
            {
                double src = (j - shiftBins) / ratio; const double wob = 1.0 + p.spread * 0.12 * (hash01 ((uint32_t) j + 777u) * 2 - 1); src *= wob;
                if (src < 0 || src >= bins - 1) { mag = 0; phase = 0; }
                else
                {
                    const size_t a = (size_t) src; const float fr = (float) (src - (double) a);
                    mag = t[a] + fr * (t[a + 1] - t[a]);
                    const size_t nn = fr > 0.5f ? a + 1 : a;
                    double w = f[nn] * ratio / wob + w0 * shiftBins;
                    double np = ac[q] + w * hop + blur * 0.6 * kPi * rng.bi(); np -= 2 * kPi * std::round (np / (2 * kPi)); ac[q] = (float) np; phase = np;
                }
            }
            M[c][q] = (float) (mag * std::cos (phase)); T[c][q] = (float) (mag * std::sin (phase));
        }
        M[c][0] = T[c][0] = 0; T[c][(size_t) bins - 1] = 0;                                       // no DC from the resynthesis
    }
    for (int k = 0; k < bins; ++k)
    {
        const size_t a = (size_t) k, y = (size_t) ((N - k) & m); const float lr = M[0][a], li = T[0][a], rr = M[1][a], ri = T[1][a];
        re[a] = lr - ri; im[a] = li + rr; if (y != a) { re[y] = lr + ri; im[y] = -li + rr; }
    }
    fft.run (re.data(), im.data(), order, true);
    for (int i = 0; i < N; ++i)
    {
        const size_t q = (size_t) ((pos + i) & m); const float w = win[(size_t) i] * (1.0f / 1.5f);
        out[0][q] += re[(size_t) i] * w; out[1][q] += im[(size_t) i] * w;
    }
}
} // namespace ta
