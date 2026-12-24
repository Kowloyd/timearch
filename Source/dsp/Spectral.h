#pragma once
#include "Common.h"

namespace ta
{
/** Radix-2 complex FFT with precomputed tables for 1024..8192. */
class FFT
{
public:
    void prepare (int maxOrder);
    void run (float* re, float* im, int order, bool inverse) const;
private:
    int maxOrd = 0; std::vector<float> c, s; std::vector<std::vector<int>> rev;
};

struct SpectralParams
{
    int order = 12; bool freeze = false;
    double blur = 0, decay = 0, feedback = 0, shiftHz = 0, spread = 0, pitch = 0, harm = 0, density = 1, lo = 20, hi = 20000, texture = 0;
};

/** STFT processor: 75 % overlap, Hann analysis and synthesis, one complex FFT carries both stereo channels.
    With neutral settings the original phases are used, so reconstruction is transparent (delayed by one frame).
    Freeze, shift and pitch use an instantaneous-frequency phase accumulator per bin. */
class Spectral
{
public:
    static constexpr int kMaxOrder = 13, kMaxN = 1 << kMaxOrder, kMaxBins = kMaxN / 2 + 1;
    void prepare (double fs); void reset();
    void update (const SpectralParams& p);
    void process (const double* inL, const double* inR, double* outL, double* outR, int n);
    const float* magnitudes() const { return S[0].data(); }
private:
    void frame();
    double fs = 48000; FFT fft; SpectralParams p; int order = 12, N = 4096, hop = 1024, pos = 0, count = 0; SwitchFader sizeFade; uint32_t frameNo = 0; Rng rng;
    std::vector<float> in[2], out[2], win, re, im, S[2], F[2], B[2], T[2], last[2], acc[2], M[2], A[2]; std::vector<double> cum;
};
} // namespace ta
