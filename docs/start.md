# The code of Blue Swirl

| Where | What |
|---|---|
| `Source/dsp/Params.h`, `Presets.h` | The one table of parameters, and the factory presets |
| `Source/dsp/Net.h` | Solver for small linear circuits, from a parts list |
| `Source/dsp/Circuit.h` | The parts lists, and the LFO and clock of the delay chip |
| `Source/dsp/Engine.h`, `Resample.h` | The audio engine, and its oversampling |
| `Source/Layout.h` | Places on the panel picture |
| `Source/Plugin*` | The JUCE side: host, presets, window |
| `tests/engine_test.cpp` | The engine against printed figures and separate formulas |
| `tools/juce` | `plugin_check` tests the plugin around the engine, `render_editor` makes a picture of the window |
| `tools/make_docs.py`, `release_check.py` | Pictures and PDF manual; is everything ready for a release? |
| `artwork` | The panel as a 3D scene for Blender's Python module `bpy` |

[circuit.md](circuit.md) explains the model and lists what is estimated.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPLUG_BUILD_TOOLS=ON
    cmake --build build --config Release

Never change after the first release: the two codes and the bundle ID in `CMakeLists.txt`, maker and product in `About.h`, and the ids in `Params.h`. DAW projects and presets depend on them.
