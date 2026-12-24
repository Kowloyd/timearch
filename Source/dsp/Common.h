#pragma once
// TimeArch DSP core - framework independent building blocks.
// Rule for every class here: prepare() may allocate, everything else is real-time safe.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#if defined(__SSE2__) || defined(_M_X64)
 #include <immintrin.h>
#endif

namespace ta
{
constexpr int    kCtl = 32;            // control-rate interval in samples; every ramp spans exactly one interval
constexpr double kPi  = 3.14159265358979323846;

inline double clampd (double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double lerp   (double a, double b, double t)   { return a + (b - a) * t; }
inline double dbToGain (double db)                    { return std::pow (10.0, db * 0.05); }
inline double gainToDb (double g)                     { return 20.0 * std::log10 (std::max (g, 1.0e-9)); }
inline double softSat (double x, double d)            { return d <= 0 ? x : x / std::sqrt (1.0 + d * d * x * x); } // |y| <= |x|
/** Transparent below `knee`, asymptotically bounded by knee + range. */
inline double safeLimit (double x, double knee = 2.0, double range = 2.0)
{
    const double a = std::abs (x);
    if (a <= knee) return x;
    const double o = (a - knee) / range;
    return std::copysign (knee + range * o / (1.0 + o), x);
}
inline uint32_t hash32 (uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; return x ^ (x >> 16);
}
inline double hash01 (uint32_t x) { return hash32 (x) * (1.0 / 4294967296.0); }

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void   seed (uint32_t v) { s = v ? v : 1u; }
    double uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s * (1.0 / 4294967296.0); }
    double bi()  { return uni() * 2.0 - 1.0; }
};

/** Flushes denormals to zero for the lifetime of the object. */
struct ScopedFlushDenormals
{
   #if defined(__SSE2__) || defined(_M_X64)
    unsigned int old = _mm_getcsr();
    ScopedFlushDenormals()  { _mm_setcsr (old | 0x8040u); }
    ~ScopedFlushDenormals() { _mm_setcsr (old); }
   #elif defined(__aarch64__) && ! defined(_MSC_VER)
    uint64_t old = 0;
    ScopedFlushDenormals()  { __asm__ __volatile__ ("mrs %0, fpcr" : "=r" (old));
                              uint64_t v = old | (1ull << 24); __asm__ __volatile__ ("msr fpcr, %0" : : "r" (v)); }
    ~ScopedFlushDenormals() { __asm__ __volatile__ ("msr fpcr, %0" : : "r" (old)); }
   #else
    ScopedFlushDenormals() {}
   #endif
};

/** Linear ramp: set() once per control tick, next() once per sample. */
struct Ramp
{
    double v = 0, inc = 0;
    void snap (double t) { v = t; inc = 0; }
    void set  (double t) { inc = (t - v) / kCtl; }
    double next()        { return v += inc; }
};

struct OnePole
{
    double a = 0, z = 0;
    void setHz (double hz, double fs) { a = std::exp (-2.0 * kPi * std::min (hz, fs * 0.49) / fs); }
    double lp (double x) { return z = x + a * (z - x); }
    double hp (double x) { return x - lp (x); }
    void reset() { z = 0; }
};

struct DCBlock
{
    double r = 0.999, x1 = 0, y1 = 0;
    void prepare (double fs, double hz = 8.0) { r = std::exp (-2.0 * kPi * hz / fs); reset(); }
    double process (double x) { const double y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

/** RBJ biquad, transposed direct form II. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    enum Type { LP, HP, BP, Peak, LowShelf, HighShelf };
    void set (Type t, double f, double q, double db, double fs)
    {
        f = clampd (f, 5.0, fs * 0.47);
        const double w = 2.0 * kPi * f / fs, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        const double A = std::pow (10.0, db / 40.0), sq = 2.0 * std::sqrt (A) * al;
        double B0 = 1, B1 = 0, B2 = 0, A0 = 1, A1 = 0, A2 = 0;
        switch (t)
        {
            case LP: B0 = B2 = (1 - c) / 2; B1 = 1 - c; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
            case HP: B0 = B2 = (1 + c) / 2; B1 = -(1 + c); A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
            case BP: B0 = al; B1 = 0; B2 = -al; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
            case Peak: B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A; break;
            case LowShelf:
                B0 = A * ((A + 1) - (A - 1) * c + sq); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - sq);
                A0 = (A + 1) + (A - 1) * c + sq; A1 = -2 * ((A - 1) + (A + 1) * c); A2 = (A + 1) + (A - 1) * c - sq; break;
            case HighShelf:
                B0 = A * ((A + 1) + (A - 1) * c + sq); B1 = -2 * A * ((A - 1) + (A + 1) * c); B2 = A * ((A + 1) + (A - 1) * c - sq);
                A0 = (A + 1) - (A - 1) * c + sq; A1 = 2 * ((A - 1) - (A + 1) * c); A2 = (A + 1) - (A - 1) * c - sq; break;
        }
        const double k = 1.0 / A0;
        b0 = B0 * k; b1 = B1 * k; b2 = B2 * k; a1 = A1 * k; a2 = A2 * k;
    }
};

/** Power-of-two circular delay. read(1) returns the most recently written sample. */
class DelayLine
{
public:
    void prepare (int maxDelay)
    {
        int n = 16; while (n < maxDelay + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; clearPos = n;
    }
    void write (double x) { buf[(size_t) w] = (float) x; w = (w + 1) & mask; }
    double read (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    double readLin (double d) const
    {
        const int i = (int) d; const double f = d - i;
        const double a = read (i), b = read (i + 1);
        return a + f * (b - a);
    }
    /** 4-point Lagrange; magnitude <= 1 in its central interval, exact at integer delays. Requires d >= 2. */
    double readCubic (double d) const
    {
        const int i = (int) d; const double f = d - i;
        if (f == 0.0) return read (i);
        const double ym = read (i - 1), y0 = read (i), y1 = read (i + 1), y2 = read (i + 2);
        const double fm = f + 1.0, f1 = f - 1.0, f2 = f - 2.0;
        return -ym * f * f1 * f2 / 6.0 + y0 * fm * f1 * f2 / 2.0 - y1 * fm * f * f2 / 2.0 + y2 * fm * f * f1 / 6.0;
    }
    int  capacity() const { return mask - 4; }
    void clearNow() { std::fill (buf.begin(), buf.end(), 0.0f); clearPos = (int) buf.size(); }
    // Incremental clearing keeps the audio thread free from large memsets while an engine is idle.
    void beginClear() { clearPos = 0; }
    bool clearSome (int n)
    {
        const int end = std::min (clearPos + n, (int) buf.size());
        std::fill (buf.begin() + clearPos, buf.begin() + end, 0.0f);
        clearPos = end; return clearPos >= (int) buf.size();
    }
private:
    std::vector<float> buf; int mask = 0, w = 0, clearPos = 0;
};

/** Schroeder all-pass around an integer delay. */
struct Allpass
{
    DelayLine d; int len = 1;
    void prepare (int maxLen) { d.prepare (maxLen); len = std::max (1, maxLen); }
    double process (double x, double k)
    {
        const double z = d.read (len), v = x + k * z;
        d.write (v);
        return z - k * v;
    }
};

inline void midSide (double& l, double& r, double width)
{
    const double m = 0.5 * (l + r), s = 0.5 * (l - r) * width;
    l = m + s; r = m - s;
}

/** Fades out, lets the owner apply a discrete change while silent, fades back in. */
struct SwitchFader
{
    double g = 1, step = 0.001; bool pending = false;
    void prepare (double fs, double ms = 25) { step = 1.0 / (fs * ms * 0.001); g = 1; pending = false; }
    void request() { pending = true; }
    bool ready() const { return pending && g <= 0.0; }
    void done() { pending = false; }
    double next() { g = pending ? std::max (0.0, g - step) : std::min (1.0, g + step); return g * g * (3 - 2 * g); }
};
} // namespace ta
