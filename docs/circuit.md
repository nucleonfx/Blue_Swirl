# The circuit behind Blue Swirl
Source: a schematic and specification sheet of a 1980s Japanese stereo chorus pedal, which is not in this repository.

Input > treble boost (IC1b) > Tone (IC1a) > both mixers (IC2), and > low-pass (Q2) > bucket brigade (IC4) > low-pass (Q3) > phase splitter (Q5) > +wet to mixer 1, -wet to mixer 2. The mixers undo the treble boost. Tone therefore works on dry and wet.

| Printed figure | Printed | Model |
|---|---|---|
| Slowest LFO period | 1.8 s | 1.76 s |
| Fastest LFO period | 90 ms | 92 ms |
| Maximum input | -4.5 dB (0 dB = 1 V) | 1.5 % distortion there at 1 kHz, 14 % 6 dB above |
| Residual noise | -53.5 dB | left out |

## Estimates (not on the schematic)
| Value | Chosen | Why | What would replace it |
|---|---|---|---|
| Supply after protection | 8.5 V | 9 V less a diode or resistor | a measurement |
| Audio op-amp swing | 3 V around half supply | single-supply 4558 type | a measurement |
| Bucket brigade: 2.5 % distortion at 1 V peak, no loss | soft curve | typical for the part | data sheet or measurement |
| Clock: 10 pF stray, 1 us discharge, threshold at half supply | | order of magnitude | the clock frequency at TP or pin 2 of IC5 |
| Transistor gain 200, Vbe 0.6 V, diode 0.55 V | | typical | - |
The clock estimates decide the delay: 1.5 to 5.8 ms at full depth, 4.2 ms at rest. A measured clock frequency is the most useful improvement.

## Stereo
Q5 sends the wet signal upright (emitter, Q9) to output 1 and upside down (collector, Q4) to output 2. On Stereo both outputs have the chorus, but added together in mono the wet cancels almost completely. On the pedal that takes a mixer; in a DAW any mono effect after the plugin does it. The Mono button, which the pedal does not have, sends output 1 to both sides.

## Simplified
Switching with the footswitch is a 10 ms crossfade to the untouched input, not the pedal's FET switching. Stereo tracks are mixed to mono at the input. RT1 (bias) is taken as well adjusted. Input coupling below 3 Hz is left out.
