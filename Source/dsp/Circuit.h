// The parts list, block by block, with the designators of the schematic. Every chosen number is in docs/circuit.md.
// JUCE-free.
#pragma once
#include <algorithm>
#include <cmath>
#include "Net.h"

namespace plug::circuit
{

constexpr double k = 1e3, M = 1e6, n = 1e-9, p = 1e-12, u = 1e-6;

// estimates: not on the schematic
constexpr double kSupply = 8.5;   // V behind the reverse protection
constexpr double kRail = 3.0;     // V, swing of the audio op-amps around half supply
constexpr double kBbdKnee = 2.24; // V; gives 2.5 % distortion at 1 V peak
constexpr double kClockStray = 10 * p,
                 kClockReset = 1.0 * u; // beside C31, and the discharge time of the clock oscillator
constexpr double kBeta = 200, kVbe = 0.6, kDiode = 0.55;

// clang-format off
inline void preEmphasis(Net& t) {               // IC1b: C3 R7 C5 R8 R9 C6. About +15 dB of treble, undone by the mixers
    t.clear(); t.source(1); t.output(4);
    t.c(1, 2, 1 * u); t.r(2, 3, 47 * k); t.c(2, 5, 6.8 * n); t.r(5, 3, 10 * k); t.r(3, 4, 47 * k); t.c(3, 4, 100 * p); t.opamp(0, 3, 4);
}
inline void toneStage(Net& t, double knob) {    // IC1a, knob 0 (low) to 1 (high)
    t.clear(); t.source(1); t.output(8);
    t.r(1, 2, 1 * k); t.c(2, 3, 2.2 * n); t.r(3, 4, (1 - knob) * 100 * k + 10); t.r(4, 5, knob * 100 * k + 10); t.r(2, 5, 33 * k); t.c(5, 0, 15 * n);
    t.c(4, 6, 10 * n); t.r(6, 0, 1 * M); t.opamp(6, 7, 8); t.r(7, 8, 51 * k); t.c(7, 9, 10 * n); t.r(9, 0, 33 * k);
}
inline void beforeDelay(Net& t) {               // C7 R11, third order low-pass around Q2
    t.clear(); t.source(1); t.output(6);
    t.c(1, 2, 33 * n); t.r(2, 0, 100 * k); t.r(2, 3, 10 * k); t.c(3, 0, 3.3 * n); t.r(3, 4, 10 * k); t.r(4, 5, 10 * k); t.c(4, 6, 8.2 * n); t.c(5, 0, 470 * p); t.follower(5, 6);
}
inline void afterDelay(Net& t) {                // C15 R20, third order low-pass around Q3
    t.clear(); t.source(1); t.output(6);
    t.c(1, 2, 22 * n); t.r(2, 3, 10 * k); t.r(3, 0, 1 * M); t.c(3, 0, 4.7 * n); t.r(3, 4, 10 * k); t.r(4, 5, 10 * k); t.c(4, 6, 8.2 * n); t.c(5, 0, 470 * p); t.follower(5, 6);
}
// IC2: dry and wet into one summing amplifier that takes the treble boost away again. Q5 drives output 1 from its emitter
// and output 2, upside down, from its collector (behind R27).
inline void mixer(Net& t, bool fromCollector) {
    t.clear(); t.source(1); t.source(2); t.output(8);
    t.r(1, 3, 47 * k); t.c(2, 4, 22 * n); t.r(4, 3, (fromCollector ? 49 : 39) * k);
    t.r(3, 5, 47 * k); t.c(3, 5, 100 * p); t.c(3, 6, 6.8 * n); t.r(6, 5, 10 * k); t.opamp(0, 3, 5);
    t.c(5, 7, 0.47 * u); t.r(7, 8, 1 * k); t.r(8, 0, 100 * k);
}
// clang-format on

// IC3: a Schmitt trigger and an integrator make a triangle; Q7, Q8 and IC5 turn it into the clock of the bucket
// brigade. Everything in volts and seconds. advance() gives the period of the oscillator; the delay chip shifts one
// stage per period.
class Modulator
{
public:
    void reset()
    {
        tri = kSupply / 2;
        up = true;
        base = 3.5;
    }
    double advance (double dt, double rate, double depth)
    {
        const double ref = kSupply / 2, high = kSupply - 1.5, low = 0.05,
                     back = 470.0 / 1000.0;                        // LA6358 output range, R45 / R42
        const double part = (5.6 + 100 * rate) / 105.6;            // VR1 with R44 below it
        const double ohms = 470 * k + 100 * k * (1 - rate) * part; // R43 and the pot behind it
        const double slope = part / (ohms * 100 * n);              // C32
        // the square is `high` while the triangle falls
        tri += dt * slope * (up ? ref - low : ref - high);
        const double top = ref + back * (ref - low), bottom = ref - back * (high - ref);
        if (up && tri >= top)
        {
            tri = 2 * top - tri;
            up = false;
        }
        else if (!up && tri <= bottom)
        {
            tri = 2 * bottom - tri;
            up = true;
        }
        const double from = ref + depth * (tri - ref), r46 = 390 * k + 100 * k * depth * (1 - depth),
                     rin = kBeta * 10 * k;
        const double g = 1 / r46 + 1 / rin, rests = (from / r46 + kVbe / rin) / g;
        base += (rests - base) * (1 - std::exp (-dt * g / (22 * n))); // C30
        const double start =
            std::clamp (base - kVbe - kDiode, 0.0, 0.95 * kSupply / 2); // D4 holds C31 here, then R49 charges it
        return 160 * k * (47 * p + kClockStray) * std::log ((kSupply - start) / (kSupply / 2)) + kClockReset;
    }
    // the frequency those equations give, in Hz, for the display
    static double hertz (double rate)
    {
        const double ref = kSupply / 2, up = ref - 0.05, down = kSupply - 1.5 - ref, part = (5.6 + 100 * rate) / 105.6,
                     tau = (470 * k + 100 * k * (1 - rate) * part) * 100 * n;
        return part / (tau * 470.0 / 1000.0 * (up + down) * (1 / up + 1 / down));
    }
    double triangle() const { return tri; }

private:
    double tri = kSupply / 2, base = 3.5;
    bool up = true;
};

} // namespace plug::circuit
