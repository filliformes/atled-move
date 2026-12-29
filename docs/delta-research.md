# Korg Delta DL-50: circuit facts and model

Sources: DL-50 Service Manual (late revision, hand corrections included), and two demo videos on YouTube
("Synthesizer Show & Tell" = unit B, "KORG DELTA Demo & Review" = unit A).
Tags: [read] off the schematic image, [derived] computed, [fitted] to a recording or to an adjustment page, [unsure].

## Signal path

| Block | Fact | Tag |
|---|---|---|
| Clock | one VCO, linear in volts; AY-3-0214 divides by 478, 451, 426, 402, 379, 358, 338, 319, 301, 284, 268, 253. So all notes of one name are phase-locked, tuning errors are the chip's own | [read]; divisors from the chip's published table |
| Keyer | 3 x S10430: 16', 8', 4', 2' squares per key. Key capacitor 0.22u: on 62k (13.6 ms), off 162k (36 ms) while another key is down, else 22M (4.8 s) | [read] |
| | gate law: P-channel transistor, threshold 2 V, 5 V across it; 13.6 V when pressed | [read] AMI 1980 catalogue p. 3.62-3.65, threshold [derived] |
| Pitch outputs | 3.3k to V_SS: the mean current of all keys leaves less voltage for each, about -0.5 dB per key added | [derived] |
| Synth mixer | sources feed the *wipers* of five 100k sliders, so faders load each other; 620k leaks the octave above at 3 % | [read] |
| Strings mixer | 16' bus: 20k/39k/75k/150k. 8' bus: 20k/36k/68k. Staircase saws. VR1 grounds one side or the other | [read] |

## Filter (IC-10, IC-11: two LM13600)

Four inverting OTA stages, 1 nF each. The resonance amplifier IC-9 drives the input (47k) **and the feet of C21 and C23**.
With p = s/wc and g = 10k/47k = 0.2128 [derived]:

    D(p) = (p+1)^4 - K (p^3 + 2p^2 + 2p - g)
    low-pass:  g / D          band-pass (input into IC-9):  Kb (p^3 + 2p^2 + 2p - g) / D,   Kb = Rf/220k

- Bass is kept with resonance (loss 1/(1+Kg), 2 dB). Resonant peak at 0.68 wc. Oscillation needs K = 1.39.
- VR12 is set by adjustment 5 to a ring losing 35 % per cycle: K = 1.265. **It never self-oscillates.** [fitted to the manual's drawing]
- Cutoff: +-15 V through 270k into 1939 ohm at Q12 = +-5.8 octaves. Mid = 1475 Hz pole, 1 kHz ring (adjustment 5).
- Ceiling 22.4 kHz pole = 15 kHz peak: R71 starves the OTAs [derived]; unit A's noise sweep stops at 15 kHz [measured].
- EG depth: the envelope *pulls the cutoff down at rest*; at the peak the cutoff is where the slider is. Two diodes give a small dead zone. 11 octaves at 5.
- Keyboard follower: 8 steps of half an octave (one per key bus), highest key wins, about 1.2 octave per octave, holds after release.
- Nonlinearity: one tanh per OTA input, 2.5 V scale. Solved without delay, two passes, 88.2 kHz.

## Envelopes and VCAs

- Synth EG, 2.2u: attack aims at 8.87 V and flips at 5.9 V; sustain 0 to 5.57 V. Attack and release 2M audio taper, decay 1M.
- Strings EG, 6.8u through diodes: 32 ms to 6.8 s. Multiple trigger shorts it by 3.3k for 8 ms per new key.
- Both VCAs: matched 2SC945 pair, Q14 sharing Q13's base. With Ebers-Moll the pair gives exactly Ib * tanh(v / 2Vt) [derived]. Base capacitor adds about 3 ms before sound.
- Single: retriggers only after all keys are up. Multiple: on each new key.

## Ensemble (KLM-239)

- Input 4th-order low-pass (12.2 kHz Q 0.98, 14.7 kHz Q 0.66); each MN3004 (256 samples) has its own clock; two 14.7 kHz sections after it.
- Each MN3004 output: a P-channel follower into 100k. Data sheet: 1.5 dB insertion loss, so 1/gm is 19k at 89 uA [derived], about 14k at the current it has here. With R15 / R16 2.2k, C11 2.2n (C24) and the 12k filter after it: -3.4 dB, and -9 dB at 8 kHz.
- Dry path darkened at 2.6 kHz (C44), sum at 4.8 kHz (C45), then a gain of 2 falling to 1 above 1.3 kHz (IC-2, C2).
- LFOs: two 3-phase 4069 rings. Clipped, the simulation gives 5.8 Hz and 0.246 Hz; strings-only passages read 5.7 to 5.9 Hz (B), and in 3 of 4 windows 5.5 to 5.9 Hz (A). The two delay lines are 120 degrees apart. D5 halves the slow-clock swing.
- Clock 9 kHz/V and LFO swing 1.8 V [fitted] to the ensemble's movement on unit C, once the level of the delayed signal was right.

## Calibration

| Check | Target | Model |
|---|---|---|
| Synth, 8' alone, A2 (adj. 3) | 0.8 Vpp, same in EG and Gate | 0.87 / 0.81 |
| Strings, C1 (adj. 4) | 0.8 Vpp | 0.88 |
| Noise, mid cutoff (adj. 6) | 3 Vpp | 2.96 (6 sigma) |
| Joystick, FM depth at the adjustment | a fifth up and down | reached at FM Depth 10 |
| Strings spectrum, 3.4 to 8.5 kHz, unit C | | 0.7 dB on three passages, 1.6 dB on three held out (3.0 and 3.5 before C11) |
| Same, unit B at 339-352 s, HIGH about -4.5, never fitted | | 1.3 dB (4.4 before C11) |

Discrete filter against D(p): `tests/filter_check.py`, within about 0.6 dB below 8 kHz (1.1 dB wide open), 3.4 dB at 16 kHz far down the slope.

## Checked on the reference unit (2025 studio takes, private, `docs/reference-presets.md`)

- The filter formula fits up to 28 partials within 0.1 to 0.6 dB; KBD follower steps, the 620k leak and the release law (straight in dB, then a dive to zero one diode drop above 0 V) are all seen. [measured]
- Key thump: unipolar keyer DC (1.2 x nominal, [fitted]) through the drawn C62 and C63..C65.
- The VCA pair is slightly asymmetric: 0.3 per volt. [fitted]

## Unit C: strings alone (Look Mum No Computer, youtube Ao_D40Wb_C4, 9:02 to 9:35, 2026-12-28)

Direct mono, no voice, panel in view: Synthesizer 0, Strings 10, Oct Balance about 9, tune -18 cents.
9:04 to 9:15: LOW and HIGH +5, Attack at the end. 9:26: both -5. 9:33: LOW -5, HIGH +5.
- EQ HIGH: the +5 to -5 difference agrees with the model within 1.5 dB up to 8.5 kHz. Ensemble 5.5 to 5.7 Hz.
- Open: around 240 Hz the model is up to 6 dB strong on some chords (keys not certain). With Attack at the end the unit reaches full
  level in about 2 s, the model in more than 4: knob taper or the video's compression, not settled.

## Not modelled, or guessed

- The full list, part by part: `components.md`.
- The leak of the octave above is 6 to 8 dB stronger on take 78 than in the model, weaker on 49.
- Drift and Width are additions; at 0 they do nothing.
