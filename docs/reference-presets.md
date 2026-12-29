# The 12 presets fitted to takes of a real DL-50

Source: 15 raw takes of one unit, the reference unit (private recordings, not in the repository). The session's track number is in the preset name.
Method: on a divide-down synth each harmonic belongs to exactly one footage, so fader balance, cutoff and resonance are read off the
partials with the filter formula of `delta-research.md`, then converted to knob positions through the solved mixer network.
Error = weighted level difference on partials within 40 dB of the strongest, model at the shipped preset, free overall gain.

| Preset | Take | Error | Notes |
|---|---|---|---|
| 77 Low Drone | 77 Delta low | 0.5 dB at 50 s | the take's cutoff is moved by hand: other moments differ (5.9 dB at 36 s). Move Cutoff |
| 77 Low Swell | 77, the five test notes at the start | shape only, about 4 dB | filter opened by the EG, VCA on Gate |
| 78 High Voice | 78 Delta High | 0.7 to 1.1 dB on the dyad | the single notes before it are swept by hand: 2.8 to 5.8 dB |
| 49 Chords A / B | 49, 16:21 and 16:23 / 16:27 | 0.7 / 0.2 to 0.7 dB | where two notes ring: up to 3.5 dB. Release 4 read from the release contour |
| 45 Round Keys | 45 Delta | 2.8 dB | the take has a boost of 4 to 6 dB (up to 10 against the formula) in the lows that no panel setting makes |
| 33 Noise Hit | 33 DELTA NOISE | about 1 dB (filter curve) | the take uses four cutoffs: 2.0, 2.3, 4.3 and 6.7 kHz pole. The preset is the second |
| 14 Lead Dark / Open | 14, 6 Feb takes | 0.7 to 3.2 / 1.2 dB | effects on the take; averaged over 176 notes. The cutoff climbs all along the take: these are two moments of it |
| 18 Drift Pad | 18 Delta | 0.5 to 2 dB | delay and reverb on the take, not in the preset; attack and release are guesses |
| 04 Glide Synth | 04 Delta synths | 1.1 to 1.7 dB | the held note only. The take's effects and noise bursts are not reproduced |
| 14 Saw Bass | 14-Delta-250207 | 0.4 dB | Its owner confirms it was the Delta. **Unexplained by the circuit**: notes 35 to 51 stretch evenly by 0.31 cent per semitone (3 to 3.5 cents per octave), and harmonics 16 and 32 sit on a smooth 1/n line, where the Delta's four squares give none. Timbre matched, tuning not |

Shared facts: MG at minimum speed (0.87 Hz), Vibrato Depth 1.1 on most takes. Strings were not found on any dry take.
KBD Follower on for 14 (leads), 18 and 78, off for 45, 49 and 14 bass; 77 holds one key, so it cannot be told. For 04 it was not tested.

## What the takes changed in the engine
- Key thump: keyer DC at 1.2 (the circuit's unipolar squares give 1), through coupling corners near 5 Hz. The earlier 0.12, from video, was wrong.
- VCA feedthrough -0.11 V (take 78; take 77 asks for about three times more).
- VCA asymmetry 0.3 per volt: sum and difference tones of two keys, 28 to 40 dB down on three tracks.
