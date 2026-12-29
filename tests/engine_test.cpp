// Tests of the audio engine against printed figures and formulas.  g++ -std=c++17 -O2 -mavx2 -mfma
// tests/engine_test.cpp && ./a.out
#include <chrono>
#include <complex>
#include <cstdio>
#include <random>
#include "../Source/dsp/Engine.h"
#include "../Source/dsp/Presets.h"
#include "tone_reference.h"
using namespace plug;
using C = std::complex<double>;
static int bad = 0, count = 0;
static void check (bool ok, const char* what, double got, double want)
{
    ++count;
    if (!ok)
        ++bad;
    std::printf ("%s %-52s %10.4g  (want %.4g)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static const double pi = 3.14159265358979;
static double db (double x)
{
    return 20 * std::log10 (std::max (x, 1e-30));
}
// amplitude at f of the last part of a block, exact number of periods not needed (Hann window)
static double level (const std::vector<float>& x, double f, double fs, size_t from)
{
    C s = 0;
    double w = 0;
    const size_t n = x.size() - from;
    for (size_t i = 0; i < n; ++i)
    {
        const double h = .5 - .5 * std::cos (2 * pi * i / n);
        s += h * (double)x[from + i] * std::polar (1.0, -2 * pi * f * i / fs);
        w += h;
    }
    return 2 * std::abs (s) / w;
}
static double netDb (Net& t, double f, double fs)
{
    std::vector<float> y ((size_t)(fs * .3));
    for (size_t i = 0; i < y.size(); ++i)
        y[i] = (float)t.step (std::sin (2 * pi * f * i / fs));
    return db (level (y, f, fs, y.size() / 2));
}
struct Run
{
    std::vector<float> l, r;
};
template <typename F>
static Run run (const ParamValues& p, double fs, double sec, F&& in, int block = 64)
{
    Engine e;
    e.setParams (p);
    e.prepare (fs);
    Run o;
    const int n = (int)(fs * sec);
    o.l.resize ((size_t)n);
    o.r.resize ((size_t)n);
    for (int i = 0; i < n; ++i)
        o.l[(size_t)i] = o.r[(size_t)i] = (float)in (i / fs);
    for (int i = 0; i < n; i += block)
    {
        float* io[2]{ o.l.data() + i, o.r.data() + i };
        e.process (io, 2, std::min (block, n - i));
    }
    return o;
}
static double period (double rate)
{
    circuit::Modulator m;
    m.reset();
    const double dt = 1e-5;
    double last = m.triangle(), lastDir = 0, first = -1, t = 0;
    int tops = 0;
    for (; t < 12; t += dt)
    {
        m.advance (dt, rate, 1);
        const double d = m.triangle() - last;
        last = m.triangle();
        if (lastDir > 0 && d < 0)
        {
            if (first < 0)
                first = t;
            else
            {
                ++tops;
                if (tops == 3)
                    return (t - first) / 3;
            }
        }
        lastDir = d;
    }
    return 0;
}
constexpr double fs = 48000;
constexpr double hi = 384000; // where the circuit blocks are compared with formulas
static auto sine (double f, double a)
{
    return [=] (double t) { return a * std::sin (2 * pi * f * t); };
}

// printed: LFO 1.8 s to 90 ms
static void lfoSpeed()
{
    {
        const double slow = period (0), fast = period (1);
        check (std::fabs (slow / 1.8 - 1) < .1, "LFO period at Rate 0, s", slow, 1.8);
        check (std::fabs (fast / .09 - 1) < .1, "LFO period at Rate 10, s", fast, .09);
    }
}

// blocks against formulas
static void blocksAgainstFormulas()
{
    double worst[4]{};
    for (double f : { 100., 400., 1000., 3000., 8000., 15000. })
    {
        const C s (0, 2 * pi * f);
        auto par = [] (C a, C b) { return a * b / (a + b); };
        Net t;
        circuit::preEmphasis (t);
        t.build (hi);
        const C zf = par (47e3, 1.0 / (s * 100e-12)), zi = 1.0 / (s * 1e-6) + par (47e3, 10e3 + 1.0 / (s * 6.8e-9));
        worst[0] = std::max (worst[0], std::fabs (netDb (t, f, hi) - db (std::abs (zf / zi))));
        const double R = 1e4, c1 = 4.7e-9, c2 = 8.2e-9, c3 = 470e-12;
        const C zlp = 1.0 / (s * s * s * R * R * R * c1 * c2 * c3 + 2.0 * s * s * R * R * c3 * (c1 + c2) +
                             s * R * (c1 + 3 * c3) + 1.0),
                zd = 1.0 + 2.0 * s * R * c3 + s * s * R * R * c2 * c3, // node behind R19, per volt at the output
            whole = zlp / (1.0 + (1.0 - zlp * zd) / R / (s * 22e-9));  // C15 feeds it and divides with C16
        Net a;
        circuit::afterDelay (a);
        a.build (hi);
        if (f >= 1000)
            worst[1] = std::max (worst[1], std::fabs (netDb (a, f, hi) - db (std::abs (whole))));
        const C zfb = par (par (47e3, 1.0 / (s * 100e-12)), 10e3 + 1.0 / (s * 6.8e-9)),
                wet = zfb / (39e3 + 1.0 / (s * 22e-9)), out = 100e3 / (101e3 + 1.0 / (s * .47e-6));
        Net m;
        circuit::mixer (m, false);
        m.build (hi);
        std::vector<float> y ((size_t)(hi * .3));
        for (size_t i = 0; i < y.size(); ++i)
            y[i] = (float)m.step (0, std::sin (2 * pi * f * i / hi));
        worst[2] = std::max (worst[2], std::fabs (db (level (y, f, hi, y.size() / 2)) - db (std::abs (wet * out))));
    }
    for (int k = 0; k < 5; ++k)
        for (int i = 0; i < 9; ++i)
        {
            Net t;
            circuit::toneStage (t, k / 4.0);
            t.build (hi);
            worst[3] = std::max (worst[3], std::fabs (netDb (t, kToneFreq[i], hi) - kToneDb[k][i]));
        }
    check (worst[0] < .05, "treble boost against its formula, dB", worst[0], 0);
    check (worst[1] < .2 /* 0.13 is the trapezoidal rule at 15 kHz, 384 kHz rate */, "low-pass after the delay, dB",
           worst[1], 0);
    check (worst[2] < .05, "mixer, wet input, dB", worst[2], 0);
    check (worst[3] < .05, "tone stage, five positions, dB", worst[3], 0);
}

// dry plus wet on one side, dry minus wet on the other: the sum has no wet left (except for R27)
static void stereoCancels()
{
    ParamValues p;
    {
        p[pDepth] = 0;
        double most = 0, wet = 0;
        for (double f : { 500., 900., 1700., 3100. })
        {
            const auto o = run (p, fs, 1, sine (f, .1));
            std::vector<float> s (o.l), d (o.l);
            for (size_t i = 0; i < s.size(); ++i)
            {
                s[i] = (o.l[i] + o.r[i]) / 2;
                d[i] = (o.l[i] - o.r[i]) / 2;
            }
            const C w (0, 2 * pi * f);
            Net t;
            circuit::preEmphasis (t);
            t.build (hi);
            Net u;
            circuit::toneStage (u, .5);
            u.build (hi);
            Net m;
            circuit::mixer (m, false);
            m.build (hi);
            const double want = netDb (t, f, hi) + netDb (u, f, hi) + netDb (m, f, hi);
            most = std::max (most, std::fabs (db (level (s, f, fs, 24000) / .1) - want));
            wet = std::max (wet, level (d, f, fs, 24000) / .1);
        }
        check (most < 1.2, "wet cancels in Out 1 + Out 2, dB off the dry path", most, 0);
        check (wet > .5, "wet is there in Out 1 - Out 2, gain", wet, 1);
    }
}

// delay by impulse, and the range of the sweep
static void delayRange()
{
    {
        ParamValues q;
        q[pDepth] = 0;
        Engine e;
        e.setParams (q);
        e.prepare (fs);
        std::vector<float> l (4800), r (4800);
        l[0] = r[0] = .5f;
        float* io[2]{ l.data(), r.data() };
        e.process (io, 2, 4800);
        // centre of gravity of the energy of the difference, less the resampling and the filters' own delay (4.4 us x
        // taps: from the DC slope of the phase)
        double num = 0, den = 0;
        for (int i = 0; i < 4800; ++i)
        {
            const double d = l[(size_t)i] - r[(size_t)i];
            num += i * d * d;
            den += d * d;
        }
        const double ms = 1000 * (num / den - e.latencySamples()) / fs;
        check (ms > e.delayMs() && ms < e.delayMs() + .25, "wet pulse arrives, ms (chip delay + filters)", ms,
               e.delayMs());
    }
    std::printf ("     delay sweep, ms:   rate  depth   shortest  longest  peak detune, cents\n");
    for (double rt : { 0., 3., 7., 10. })
        for (double de : { 3., 6., 10. })
        {
            ParamValues q;
            q[pRate] = rt;
            q[pDepth] = de;
            Engine e;
            e.setParams (q);
            e.prepare (fs);
            float z[2][16]{};
            float* io[2]{ z[0], z[1] };
            double lo = 1e9, hi2 = 0, was = 0, most = 0;
            for (int i = 0; i < 12000; ++i)
            {
                e.process (io, 2, 16);
                const double d = e.delayMs();
                lo = std::min (lo, d);
                hi2 = std::max (hi2, d);
                if (i > 0)
                    most = std::max (most, std::fabs (d - was) / (16000. / fs));
                was = d;
            }
            std::printf ("                        %4.0f  %4.0f   %7.2f  %7.2f   %6.0f\n", rt, de, lo, hi2,
                         1200 * std::log2 (1 + most));
            if (rt == 0 && de == 10)
                check (hi2 / lo > 1.5, "sweep at full depth, longest / shortest", hi2 / lo, 2);
        }
}

// printed: maximum input -4.5 dB (0 dB = 1 V rms)
static void distortion()
{
    {
        const double full = std::pow (10, -4.5 / 20) * std::sqrt (2.0) / kVoltsPerFullScale;
        auto dist = [&] (double a)
        {
            ParamValues q;
            q[pDepth] = 0;
            const auto o = run (q, fs, 1, sine (1000, a));
            double h = 0;
            for (int k = 2; k < 8; ++k)
                h += std::pow (level (o.l, 1000. * k, fs, 24000), 2);
            return 100 * std::sqrt (h) / level (o.l, 1000, fs, 24000);
        };
        std::printf (
            "     distortion at 1 kHz: %.2f %% at -20 dBV, %.2f %% at the printed maximum, %.2f %% 6 dB above\n",
            dist (.1 * std::sqrt (2.) / 1.5), dist (full), dist (2 * full));
        check (dist (full) < 10, "distortion at printed maximum input, %", dist (full), 10);
    }
}

static void silenceAndRateDisplay()
{
    {
        ParamValues q;
        const auto o = run (q, fs, .5, [] (double) { return 0; });
        double top = 0;
        for (float v : o.l)
            top = std::max (top, (double)std::fabs (v));
        check (top == 0, "silence stays silence", top, 0);
    }
    {
        double w = 0;
        for (double r : { 0., .02, .1, .5, 1. })
            w = std::max (w, std::fabs (circuit::Modulator::hertz (r) * period (r) - 1));
        check (w < .01, "displayed rate against the running LFO", w, 0);
    }
}

// Out 1 does not care about the Out 2 switch; summed to mono the wet cancels on Stereo, and Mono prevents it
static void outputSwitchAndMono()
{
    {
        ParamValues q;
        auto in = sine (900, .1);
        auto wobble = [&] (const std::vector<float>& x)
        {
            double lo = 1e9, hi2 = 0;
            for (size_t i = 24000; i + 960 < x.size(); i += 480)
            {
                double e = 0;
                for (int k = 0; k < 960; ++k)
                    e += x[i + (size_t)k] * x[i + (size_t)k];
                lo = std::min (lo, e);
                hi2 = std::max (hi2, e);
            }
            return 10 * std::log10 (hi2 / lo);
        };
        auto sum = [] (Run o)
        {
            for (size_t i = 0; i < o.l.size(); ++i)
                o.l[i] = (o.l[i] + o.r[i]) / 2;
            return o.l;
        };
        const auto st = run (q, fs, 4, in);
        q[pOut2] = 0;
        const auto di = run (q, fs, 4, in);
        q[pOut2] = 1;
        q[pMono] = 1;
        const auto mo = run (q, fs, 4, in);
        check (st.l == di.l, "Out 1 is the same on Direct and Stereo", st.l == di.l, 1);
        check (wobble (st.l) > 6 && wobble (st.r) > 6, "chorus on both outputs on Stereo, dB of movement",
               wobble (st.r), 10);
        check (wobble (sum (st)) < 2, "summed to mono the wet cancels, dB of movement", wobble (sum (st)), 0);
        check (wobble (sum (mo)) > 6 && mo.l == mo.r, "with Mono on it survives", wobble (sum (mo)), 10);
    }
}

// Direct: the right side is the input
static void directAndBypass()
{
    {
        ParamValues q;
        q[pOut2] = 0;
        const auto o = run (q, fs, 1, sine (1000, .1));
        check (std::fabs (db (level (o.r, 1000, fs, 24000) / .1)) < .02, "Out 2 on Direct, dB off the input",
               db (level (o.r, 1000, fs, 24000) / .1), 0);
    }
    {
        ParamValues q;
        q[pBypass] = 1;
        auto in = sine (1000, .1);
        const auto o = run (q, fs, .2, in);
        double w = 0;
        for (size_t i = 100; i < o.l.size(); ++i)
            w = std::max (w, std::fabs (o.l[i] - in ((i - 31) / fs)));
        check (w < 1e-6, "bypass is the delayed input", w, 0);
    }
}

// block size, abuse, rates
static void robustness()
{
    const ParamValues p;
    {
        std::mt19937 g (1);
        std::vector<float> n (48000);
        for (auto& v : n)
            v = (float)(g() / 4294967296. - .5);
        auto in = [&] (double t) { return n[(size_t)std::min<double> (t * fs + .5, 47999)]; };
        const auto a = run (p, fs, .5, in, 1), b = run (p, fs, .5, in, 7), c = run (p, fs, .5, in, 64);
        check (a.l == b.l && a.r == c.r, "same with buffers of 1, 7 and 64", a.l == b.l, 1);
    }
    for (double f : { 44100., 48000., 96000., 192000. })
    {
        Engine e;
        ParamValues q;
        e.setParams (q);
        e.prepare (f);
        std::mt19937 g (2);
        double top = 0;
        for (int i = 0; i < 3000; ++i)
        {
            for (const auto& d : kParams)
                if (d.index != pOutput && g() % 9 == 0)
                    q[d.index] = d.kind == Kind::Float ? d.lo + (d.hi - d.lo) * (g() % 101) / 100. : (double)(g() % 2);
            e.setParams (q);
            float z[2][64];
            for (auto& c : z)
                for (float& v : c)
                    v = (float)(g() / 2147483648. - 1) * (i % 50 == 0 ? 1e6f : 1.f);
            if (i % 700 == 0)
                z[0][3] = NAN;
            float* io[2]{ z[0], z[1] };
            e.process (io, 2, 64);
            for (int k = 0; k < 64; ++k)
                top = std::max ({ top, (double)std::fabs (z[0][k]), std::isfinite (z[1][k]) ? 0. : 1e9 });
        }
        char what[64];
        std::snprintf (what, 64, "abuse at %.0f Hz, highest peak", f);
        check (top < 700 && e.emergencyResets() == 0, what, top, 0);
    }
    {
        ParamValues q;
        q[pDepth] = 0;
        double ref = 0;
        for (double f : { 48000., 44100., 96000. })
        {
            const auto o = run (q, f, 1, sine (2500, .1));
            const double d = db (level (o.l, 2500, f, (size_t)(f / 2)) / .1);
            if (f == 48000)
                ref = d;
            else
                check (std::fabs (d - ref) < .3, "same level at another sample rate, dB", d, ref);
        }
    }
}

static void presetLoudness()
{
    {
        std::printf ("     presets (loudness of Out 1, noise-like guitar band):");
        double lo = 1e9, hi2 = -1e9;
        for (const auto& s : factoryPresets())
        {
            ParamValues q;
            applyPreset (s, q);
            std::mt19937 g (3);
            double z = 0, z2 = 0;
            const auto o = run (q, fs, 2,
                                [&] (double)
                                {
                                    z += .15 * ((g() / 2147483648. - 1) * .2 - z);
                                    z2 += .02 * (z - z2);
                                    return z - z2;
                                });
            double e = 0;
            for (size_t i = 0; i < o.l.size(); ++i)
                e += o.l[i] * o.l[i];
            const double d = 10 * std::log10 (e / o.l.size());
            lo = std::min (lo, d);
            hi2 = std::max (hi2, d);
            std::printf (" %.1f", d);
        }
        std::printf ("\n");
        check (hi2 - lo < 4, "spread of the presets, dB", hi2 - lo, 0);
    }
}

static void cpuLoad()
{
    const ParamValues p;
    {
        const auto a = std::chrono::steady_clock::now();
        run (p, fs, 20, sine (400, .2));
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count();
        std::printf ("     CPU at 48 kHz: %.2f %% of a core\n", 5 * s);
    }
}

int main()
{
    lfoSpeed();
    blocksAgainstFormulas();
    stereoCancels();
    delayRange();
    distortion();
    silenceAndRateDisplay();
    outputSwitchAndMono();
    directAndBypass();
    robustness();
    presetLoudness();
    cpuLoad();
    std::printf ("%d checks, %d failed\n", count, bad);
    return bad > 0;
}
