// Linear-phase half-band resampling by 2. JUCE-free.
// h[n] = 0.5 sinc((n - c) / 2) * kaiser(n), 4K + 3 taps; every other tap is zero, so one short FIR plus a delay.
// Up plus down delays by 2K + 1 samples at the lower rate.
#pragma once
#include <cmath>

namespace plug
{

template <int K>
class HalfBand
{
public:
    static constexpr int kTaps = 2 * K + 2, kLatency = 2 * K + 1;
    HalfBand()
    {
        const double beta = 8.96, c = 2 * K + 1;
        for (int j = 0; j < kTaps; ++j)
        {
            const double m = 2 * j - c, r = m / c;
            h[j] = (float)(std::sin (kPi * m / 2) / (kPi * m) * bessel (beta * std::sqrt (1 - r * r)) / bessel (beta));
        }
    }
    void reset() { *this = HalfBand(); }
    void up (float x, float& a, float& b)
    {
        const float* w = push (u, x);
        a = 2.0f * dot (w);
        b = w[K];
    }
    float down (float a, float b)
    {
        const float* wa = push (d, a);
        const float* wb = push (e, b);
        return dot (wa) + 0.5f * wb[K + 1];
    }

private:
    static constexpr double kPi = 3.14159265358979323846;
    struct Line
    {
        float x[2 * kTaps]{};
        int at = 0;
    };
    static double bessel (double x)
    {
        double sum = 1, term = 1;
        for (int k = 1; k < 64; ++k)
        {
            term *= 0.25 * x * x / ((double)k * k);
            sum += term;
        }
        return sum;
    }
    static inline const float* push (Line& l, float v)
    { // newest first
        l.at = l.at == 0 ? kTaps - 1 : l.at - 1;
        l.x[l.at] = l.x[l.at + kTaps] = v;
        return l.x + l.at;
    }
    inline float dot (const float* w) const
    { // four running sums, so it vectorises
        float s[4]{};
        for (int j = 0; j < kTaps; j += 4)
            for (int q = 0; q < 4; ++q)
                s[q] += w[j + q] * h[j + q];
        return (s[0] + s[1]) + (s[2] + s[3]);
    }
    float h[kTaps];
    Line u, d, e;
};

} // namespace plug
