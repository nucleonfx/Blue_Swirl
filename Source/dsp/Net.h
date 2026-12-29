// A small linear circuit from its parts list: resistors, capacitors, ideal op-amps (and followers), up to two inputs,
// one output. Trapezoidal rule. build() solves the nodal equations once; step() is one small matrix product. Node 0 is
// signal ground. JUCE-free.
#pragma once
#include <algorithm>
#include <cmath>
#include <utility>

namespace plug
{

class Net
{
public:
    static constexpr int kNodes = 14, kCaps = 6;
    void clear() { nr = nc = na = nIn = 0; } // keeps the charge, so a pot can move while it plays
    void r (int a, int b, double ohm) { res[nr++] = { a, b, 1.0 / ohm }; }
    void c (int a, int b, double farad) { cap[nc++] = { a, b, farad }; }
    void opamp (int plus, int minus, int out)
    {
        amp[na][0] = plus;
        amp[na][1] = minus;
        amp[na++][2] = out;
    }
    void follower (int in, int out) { opamp (in, out, out); }
    void source (int node) { in[nIn++] = node; }
    void output (int node) { out = node; }

    void build (double fs)
    {
        int nodes = 0;
        for (int i = 0; i < nr; ++i)
            nodes = std::max ({ nodes, res[i].a, res[i].b });
        for (int i = 0; i < nc; ++i)
            nodes = std::max ({ nodes, cap[i].a, cap[i].b });
        for (int i = 0; i < na; ++i)
            for (int k : amp[i])
                nodes = std::max (nodes, k);
        const int n = nodes + nIn + na, rhs = nIn + nc; // unknowns: node voltages, source and op-amp currents
        double m[kNodes + 6][kNodes + 6 + kCaps + 2]{};
        auto at = [&] (int row, int col, double v)
        {
            if (row > 0 && col > 0)
                m[row - 1][col - 1] += v;
        };
        auto stamp = [&] (int a, int b, double g)
        {
            at (a, a, g);
            at (b, b, g);
            at (a, b, -g);
            at (b, a, -g);
        };
        for (int i = 0; i < nr; ++i)
            stamp (res[i].a, res[i].b, res[i].v);
        for (int i = 0; i < nc; ++i)
        {
            g2[i] = 4.0 * cap[i].v * fs;
            stamp (cap[i].a, cap[i].b, 0.5 * g2[i]);
            if (cap[i].a > 0)
                m[cap[i].a - 1][n + nIn + i] += 1; // history current of the capacitor
            if (cap[i].b > 0)
                m[cap[i].b - 1][n + nIn + i] -= 1;
        }
        for (int i = 0; i < nIn; ++i)
        {
            at (in[i], nodes + i + 1, 1);
            at (nodes + i + 1, in[i], 1);
            m[nodes + i][n + i] = 1;
        }
        for (int i = 0; i < na; ++i)
        {
            const int k = nodes + nIn + i + 1;
            at (amp[i][2], k, 1);
            at (k, amp[i][0], 1);
            at (k, amp[i][1], -1);
        }
        for (int k = 0; k < n; ++k)
        {
            int p = k;
            for (int i = k + 1; i < n; ++i)
                if (std::fabs (m[i][k]) > std::fabs (m[p][k]))
                    p = i;
            if (p != k)
                for (int j = 0; j < n + rhs; ++j)
                    std::swap (m[k][j], m[p][j]);
            const double d = 1.0 / m[k][k];
            for (int j = k; j < n + rhs; ++j)
                m[k][j] *= d;
            for (int i = 0; i < n; ++i)
                if (i != k && m[i][k] != 0)
                {
                    const double f = m[i][k];
                    for (int j = k; j < n + rhs; ++j)
                        m[i][j] -= f * m[k][j];
                }
        }
        for (int j = 0; j < rhs; ++j)
        {
            yv[j] = m[out - 1][n + j];
            for (int i = 0; i < nc; ++i)
                cv[i][j] = (cap[i].a > 0 ? m[cap[i].a - 1][n + j] : 0) - (cap[i].b > 0 ? m[cap[i].b - 1][n + j] : 0);
        }
    }
    void rest()
    {
        for (double& v : h)
            v = 0;
    }
    double step (double x0, double x1 = 0)
    {
        const double x[2]{ x0, x1 };
        double y = 0, v[kCaps];
        for (int j = 0; j < nIn; ++j)
            y += yv[j] * x[j];
        for (int j = 0; j < nc; ++j)
            y += yv[nIn + j] * h[j];
        for (int i = 0; i < nc; ++i)
        {
            v[i] = 0;
            for (int j = 0; j < nIn; ++j)
                v[i] += cv[i][j] * x[j];
            for (int j = 0; j < nc; ++j)
                v[i] += cv[i][nIn + j] * h[j];
        }
        for (int i = 0; i < nc; ++i)
            h[i] = g2[i] * v[i] - h[i];
        return y;
    }

private:
    struct Part
    {
        int a, b;
        double v;
    };
    Part res[12]{}, cap[kCaps]{};
    int amp[2][3]{}, in[2]{}, out = 1, nr = 0, nc = 0, na = 0, nIn = 0;
    double yv[kCaps + 2]{}, cv[kCaps][kCaps + 2]{}, g2[kCaps]{}, h[kCaps]{};
};

} // namespace plug
