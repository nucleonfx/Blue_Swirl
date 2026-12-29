#!/usr/bin/env python3
"""Tone stage response from complex nodal equations, written apart from the engine's circuit code. Writes tests/tone_reference.h."""

import numpy as np
from pathlib import Path


def tone(f, x):
    s = 2j * np.pi * f
    Y = np.zeros((4, 4), complex)
    I = np.zeros(4, complex)  # A (after R29), H, W, L

    def g(a, b, y):
        Y[a, a] += y
        if b is not None:
            Y[b, b] += y
            Y[a, b] -= y
            Y[b, a] -= y

    Y[0, 0] += 1 / 1e3
    I[0] = 1 / 1e3
    g(0, 1, s * 2.2e-9)
    g(1, 2, 1 / ((1 - x) * 1e5 + 10))
    g(2, 3, 1 / (x * 1e5 + 10))
    g(0, 3, 1 / 33e3)
    g(3, None, s * 15e-9)
    zin = 1e6 + 1 / (s * 10e-9)
    g(2, None, 1 / zin)
    v = np.linalg.solve(Y, I)[2] * 1e6 / zin
    return v * (1 + 51e3 / (33e3 + 1 / (s * 10e-9)))


F = [50, 100, 200, 400, 800, 1600, 3200, 6400, 12000]
rows = [", ".join(f"{20*np.log10(abs(tone(f, x))):.4f}" for f in F) for x in (0, 0.25, 0.5, 0.75, 1)]
Path(__file__).resolve().parent.parent.joinpath("tests/tone_reference.h").write_text(
    "// Made by tools/tone_reference.py: dB at each frequency, for Tone 0, 2.5, 5, 7.5, 10\n#pragma once\nconstexpr double kToneFreq[] { "
    + ", ".join(map(str, F))
    + " };\nconstexpr double kToneDb[5][9] {\n    { "
    + " },\n    { ".join(rows)
    + " } };\n"
)
print("\n".join(rows))
