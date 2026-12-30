# Blue Swirl

A warm bucket-brigade stereo chorus for guitar and keys, from slow shimmer to rotary wobble. VST®3 for Windows and macOS, and Audio Unit for macOS.

![The window of Blue Swirl](docs/gallery/window.png)

It's free. I'm sharing it so you don't have to build the same thing from scratch.

Inspired by the Arion SCH-1, a stereo chorus pedal from the 1980s, and modelled from its schematic. There is no affiliation with its maker, the name belongs to its owner, and this is not an exact copy.

## Download and install

Get the zip for your system from the [Releases page](https://github.com/nucleonfx/Blue_Swirl/releases) and follow `INSTALL.txt` in it. The plugin is not signed, so your system may warn about it. Only continue if you downloaded it from that page.

## Use

The [manual](docs/BlueSwirl_Manual.pdf) explains every control.

## Tested on

| System | Tested in |
|---|---|
| Windows | Reaper |
| macOS | Built automatically, not tested on a Mac yet |

**Important:** anything after Blue Swirl that adds both sides together to mono cancels the chorus on Stereo. Set an amp simulator after it to stereo, or switch on Mono under I/O.

## Build it yourself

You need Git, CMake 3.22 or later, and Visual Studio 2022 (Windows, with "Desktop development with C++") or Xcode (macOS). JUCE 8.0.18 is downloaded automatically.

```
git clone https://github.com/nucleonfx/Blue_Swirl.git
cd Blue_Swirl
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target BlueSwirl_VST3
```

The plugin appears in `build/BlueSwirl_artefacts/Release/VST3`. You can also fork the repository: GitHub then builds it for you after every push, under **Actions**. [docs/start.md](docs/start.md) explains the code.

If you share your own version, give it another name, plugin code and bundle ID, so that both can be installed side by side.

## Support

This is a hobby project. I can't promise support or updates.

## Use of AI

AI tools wrote part of the code and documentation, under my direction.

## Licence

Copyright (C) 2026 Rutger Ockhorst (Nucleon FX). Free software under the [GNU Affero General Public License, version 3 only](LICENSE) (`AGPL-3.0-only`), without any warranty. You may use, change and share it. If you share it, changed or not, you must also offer the source code under the same licence. Music you make with it is yours.

[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists the parts by others.

VST is a registered trademark of Steinberg Media Technologies GmbH.
