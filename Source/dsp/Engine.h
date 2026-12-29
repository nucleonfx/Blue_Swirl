// The audio engine. JUCE-free. The audio thread allocates nothing.
//   mono input -> Input -> [up x2] -> treble boost -> Tone -+-> mixer 1 -> [down] -> Out 1
//                                                          +-> low-pass -> bucket brigade -> low-pass -> +wet to mixer
//                                                          1, -wet to mixer 2
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Circuit.h"
#include "Params.h"
#include "Resample.h"

namespace plug
{

constexpr double kVoltsPerFullScale = 1.5; // 0 dBFS = 1.5 V peak at the jack

class Engine
{
public:
    void setParams (const ParamValues& p) { target = p; } // any time, audio thread; smoothed inside
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        over = fs < 80000.0;
        rate = over ? 2 * fs : fs;
        chunk = std::max (8, (int)std::lround (rate / 6000.0));
        ring.assign ((size_t)1 << (int)std::ceil (std::log2 (0.02 * rate + 64)), 0.0f);
        mask = (int)ring.size() - 1;
        phases.assign (kHistory, 0.0);
        smooth = 1 - std::exp (-(chunk / rate) / 0.02);
        fadeStep = 1 / (0.01 * fs);
        latency = over ? HalfBand<15>::kLatency : 0;
        cur = target;
        restart();
        wet = target.on (pBypass) ? 0 : 1;
        side = target.on (pOut2) ? 1 : 0;
        mono = target.on (pMono) ? 1 : 0;
    }
    int latencySamples() const { return latency; }
    double delayMs() const { return 1000 * delay / rate; }
    long emergencyResets() const { return resets; }

    void process (float* const* io, int channels, int n)
    {
        if (channels < 1)
            return;
        const bool stereo = channels > 1;
        for (int i = 0; i < n; ++i)
        {
            float dry[2]{ clean (io[0][i]), stereo ? clean (io[1][i]) : 0.0f };
            const float x = stereo ? 0.5f * (dry[0] + dry[1]) : dry[0];
            for (int ch = 0; ch < 2; ++ch)
            {
                past[ch][at] = dry[ch];
                dry[ch] = past[ch][(at - latency) & (kDryLine - 1)];
            }
            at = (at + 1) & (kDryLine - 1);
            const double in = x * inGain;
            double a, b;
            if (over)
            {
                float u0, u1, a0, a1, b0, b1;
                up.up ((float)in, u0, u1);
                tick (u0, a0, b0);
                tick (u1, a1, b1);
                a = down[0].down (a0, a1);
                b = down[1].down (b0, b1);
            }
            else
            {
                float a0, b0;
                tick ((float)in, a0, b0);
                a = a0;
                b = b0;
            }
            if (!std::isfinite (a + b))
            {
                restart();
                ++resets;
                a = b = 0;
            }
            wet = target.on (pBypass) ? std::max (0.0, wet - fadeStep) : std::min (1.0, wet + fadeStep);
            side = target.on (pOut2) ? std::min (1.0, side + fadeStep) : std::max (0.0, side - fadeStep);
            mono = target.on (pMono) ? std::min (1.0, mono + fadeStep) : std::max (0.0, mono - fadeStep);
            b += (a - b) * mono; // Out 1 on both sides: the wet cannot cancel
            const double g = outGain * wet;
            io[0][i] = (float)(g * a + (1 - wet) * dry[0]);
            if (stereo)
                io[1][i] = (float)(g * b + (1 - wet) * dry[1]);
        }
        for (int ch = 2; ch < channels; ++ch)
            std::fill (io[ch], io[ch] + n, 0.0f);
    }

private:
    static constexpr int kStages = 1024;  // of the bucket brigade
    static constexpr int kHistory = 1024; // control chunks of clock history, a power of two
    static constexpr int kDryLine = 64;   // samples of untouched input kept for the bypass, a power of two

    static float clean (float v) { return std::isfinite (v) ? std::clamp (v, -32.0f, 32.0f) : 0.0f; }
    static double rail (double v) { return std::clamp (v, -circuit::kRail, circuit::kRail); }

    void tick (float x, float& outA, float& outB)
    {
        if (left == 0)
        {
            control();
            left = chunk;
        }
        --left;
        delay += delayStep;
        const double boosted = rail (pre.step (x)), toned = rail (tone.step (boosted));
        const double v = before.step (toned);
        ring[(size_t)pos] =
            (float)(v /
                    std::sqrt (1 +
                               v * v / (circuit::kBbdKnee * circuit::kBbdKnee))); // the bucket brigade saturates softly
        // four-point Lagrange read
        const int whole = (int)delay;
        const double f = delay - whole;
        const double y0 = ring[(size_t)((pos - whole + 1) & mask)], y1 = ring[(size_t)((pos - whole) & mask)],
                     y2 = ring[(size_t)((pos - whole - 1) & mask)], y3 = ring[(size_t)((pos - whole - 2) & mask)];
        double y = -f * (f - 1) * (f - 2) / 6 * y0 + (f + 1) * (f - 1) * (f - 2) / 2 * y1 -
                   (f + 1) * f * (f - 2) / 2 * y2 + (f + 1) * f * (f - 1) / 6 * y3;
        pos = (pos + 1) & mask;
        const double w = after.step (y);
        const double a = rail (mixA.step (toned, w)), b = rail (mixB.step (toned, -w));
        direct += (x - direct) * directA; // C4 with R6: the untouched input
        outA = (float)(a / kVoltsPerFullScale);
        outB = (float)((side * b + (1 - side) * (x - direct)) / kVoltsPerFullScale);
    }
    void restart()
    {
        circuit::preEmphasis (pre);
        circuit::beforeDelay (before);
        circuit::afterDelay (after);
        circuit::mixer (mixA, false);
        circuit::mixer (mixB, true);
        for (Net* net : { &pre, &before, &after, &mixA, &mixB })
        {
            net->build (rate);
            net->rest();
        }
        circuit::toneStage (tone, cur[pTone] / 10);
        tone.build (rate);
        tone.rest();
        up.reset();
        for (auto& d : down)
            d.reset();
        std::fill (ring.begin(), ring.end(), 0.0f);
        for (auto& c : past)
            for (float& v : c)
                v = 0;
        pos = at = left = 0;
        direct = 0;
        directA = 1 - std::exp (-1 / (0.47e-6 * 100e3 * rate));
        gains();
        // fill the clock's history as if it had been running
        lfo.reset();
        double t = 0;
        const double dt = chunk / rate;
        for (int i = 0; i < 4000; ++i)
            t = lfo.advance (dt, cur[pRate] / 10, cur[pDepth] / 10);
        stagesNow = 0;
        head = 0;
        tail = -1;
        for (int i = 0; i < (int)phases.size(); ++i)
            phases[(size_t)i] = 0;
        for (int i = 0; i < 512; ++i)
            pushPhase (dt / t);
        delay = findDelay();
        delayStep = 0;
    }
    void gains()
    {
        inGain = kVoltsPerFullScale * std::pow (10.0, cur[pInput] / 20);
        outGain = std::pow (10.0, cur[pOutput] / 20);
    }
    bool glide (ParamId i)
    {
        double& v = cur[i];
        const double t = target[i];
        if (v == t)
            return false;
        if (std::fabs (v - t) < 2e-3)
            v = t;
        else
            v += (t - v) * smooth;
        return true;
    }
    // Charge leaves the chip when 1024 clock steps have passed since it went in, however the clock moved in between.
    // `phases` holds the number of steps so far, once per chunk; `tail` walks behind to where that charge went in.
    void pushPhase (double steps)
    {
        stagesNow += steps;
        ++head;
        phases[(size_t)(head & (kHistory - 1))] = stagesNow;
    }
    double findDelay()
    {
        const double want = stagesNow - kStages;
        tail = std::max (tail, head - 1000);
        while (tail + 1 < head && phases[(size_t)((tail + 1) & (kHistory - 1))] <= want)
            ++tail;
        const double a = phases[(size_t)(tail & (kHistory - 1))], b = phases[(size_t)((tail + 1) & (kHistory - 1))];
        const double from = (double)tail + (b > a ? std::clamp ((want - a) / (b - a), 0.0, 1.0) : 0.0);
        return std::clamp (((double)head - from) * chunk, 4.0, (double)mask - 8);
    }
    void control()
    {
        glide (pRate);
        glide (pDepth);
        if (glide (pTone))
        {
            circuit::toneStage (tone, cur[pTone] / 10);
            tone.build (rate);
        }
        bool moved = glide (pInput);
        moved |= glide (pOutput);
        if (moved)
            gains();
        const double dt = chunk / rate;
        pushPhase (dt / lfo.advance (dt, cur[pRate] / 10, cur[pDepth] / 10));
        if (stagesNow > 1e9)
        {
            for (double& v : phases)
                v -= 1e9;
            stagesNow -= 1e9;
        }
        delayStep = (findDelay() - delay) / chunk;
    }

    double fs = 48000, rate = 96000, smooth = .01, fadeStep = .002, wet = 1, side = 1, mono = 0, inGain = 1.5,
           outGain = 1, direct = 0, directA = 0;
    double delay = 400, delayStep = 0, stagesNow = 0;
    int chunk = 16, latency = 0, left = 0, at = 0, pos = 0, mask = 0;
    std::int64_t head = 0, tail = 0;
    bool over = true;
    long resets = 0;
    ParamValues target, cur;
    Net pre, tone, before, after, mixA, mixB;
    circuit::Modulator lfo;
    HalfBand<15> up, down[2];
    std::vector<float> ring;
    std::vector<double> phases;
    float past[2][kDryLine]{};
};

} // namespace plug
