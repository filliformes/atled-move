# DL-50: every part of the circuit diagrams, and where it is in Atled

Full read of the service manual's five circuit pages (native 1700 x 2340 scans, enlarged tiles), the parts list, and the AMI data sheet of
the S10430 (1980 catalogue, pages 3.62 to 3.65), 2026-12-28. The KLM-183B power supply has no diagram in the manual.

- **yes**: computed in `src/engine/delta.c`. **lumped**: inside a value of the model. **none**: no effect on the sound, with the reason.
- **new**: missing until this read. Tests: `tests/circuit.c`.
- An independent reader then redid the inventory from the diagrams alone and compared it with the code: no wrong value, sign or stage
  order, no part missing from this list, and eight effects treated too simply. Seven are in, marked **new (review)**.

## KLM-238, generator and keyers (page 4-2)

| Parts | Job | Atled |
|---|---|---|
| 2 x 2SC1834, R197-R204, C50-C54, 4069, C55, R207, R208 | master clock, linear in volts | yes, as a frequency |
| IC-7, R212, R214, R215, C60, C59, R213 | sums TUNE, VIB, JOYSTICK; C60 = 2.2 ms | yes; C59 / R213 act at power-on only |
| D199, IC-7b, R216-R221 | temperature compensation | none: cancels a drift that is not modelled |
| R222-R226 | weights of vibrato, joystick, tune | yes |
| 4013, R209, R227, OCT SW | octave, low C | yes |
| AY-3-0214, C57, C58, R210, R211, C56 | twelve divisors 478 to 253 | yes |
| R1-R49, R50-R98, R99-R147, R148-R196, D1-D98, C1-C49 | key capacitors: 13.6 ms on, 36 ms or 4.8 s off | yes; diode drops lumped in the 13.6 V |
| 3 x S10430 | dividers and 4 keyers per key | **new**: transistor law from the data sheet (was a guessed straight line) |
| R228-R231 (3.3k), C62 (47u), C63-C65 (10u) | pitch outputs | **new**: their voltage droops with the number of keys (about -0.5 dB for each key added, -2.3 dB for six); the same node makes the key thump, now with the drawn values |
| IC-8, IC-9, R232-R235 | current to voltage | yes. Clipping would need about 17 keys: none |
| C66-C73 (220p) | clean up the clock lines | none: digital |
| C61 | +10 V supply | none |

As a high-pass on the tone itself, C62-C65 (1 and 4.8 Hz) change the lowest note by less than 0.03 dB: not computed.

## KLM-236, synthesizer (page 5)

| Parts | Job | Atled |
|---|---|---|
| R1-R8, IC-2, Q9, R36-R39 | senses the keys' current | yes, as key events |
| Q1-Q8, R9-R26 | keyboard follower ladder, 8 steps | yes |
| R27, C1, D1, R30, IC-2, R28, R29, R31 | scaling; C1 delays a step down by 3 ms | **new**: C1 and D1 |
| Q15, R32-R35, C3, C4, D2, D3, IC-5, R107 | holds the voltage after release | yes. **new**: it only opens 7 ms or more after a detached key. Pinch-off voltage typical [unsure] |
| C2, R40, R41, R42, IC-1, D4, D5, R43 | pulse on each new key | **new (review)**: 7.7 ms for one key, 14 ms for three struck together; also on the first key |
| R48, C5, R49, IC-1, R50 | Single: 5.9 ms late | **new**, with every other trigger delay behind `Key Delay`, off by default |
| R44, R45, Q10 | release control of the keyers | yes |
| R77, C9, D6, R78, Q11, R79, D7, R81, R80, C8, R83-R85, IC-3 | trigger shaping, about 1.2 ms on and 1.5 ms off | **new** |
| R46, R47, R82, EXT TRIGGER, TRIG OUT | jacks | none: no jack on the Move |
| R51-R65, VR1-VR5, IC-8 | mixer, sliders load each other, 620k leaks | yes |
| R118, R119, R121-R137, R142, C21-C24, IC-10, IC-11 | four OTA stages | yes. **new (review)**: the 13600's buffers cannot sink, so R137 stops the output at -1.4 V and R122, R127, R132 the others at -3.75 V |
| R138, R139, R141, VR12, VR13, IC-9, R140 | resonance, band-pass input, 13 V clip | yes |
| R133 (10M), VR11, R115 | trims a leak and the centre frequency | lumped in the adjusted centre |
| Q12, IC-9, R108-R110, R112, D9, C20, R71 | exponential converter, 22 kHz ceiling | yes |
| R114, R116, R117, VR10, VR15, IC-8, two diodes | cutoff sum, EG depth with its dead zone | yes |
| C25 (0.1u) at the joystick input | 0.25 ms | none: the sources stop at 16 Hz |
| R113, EXT fc | jack | none |
| IC-4, R66-R76, C6, VR6-VR9, IC-5, IC-6, R70-R73, C7, D8 | ADSR | yes |
| diode from C6 to the sustain supply | clamps C6 near 6.1 V | none: the attack ends at 5.9 V |
| R86-R92, IC-6, IC-7 | envelope and its inverse | yes |
| R93, R94, C10 | Gate mode, 5.2 V, 0.13 ms | yes; C10 none |
| R95-R98, VR14, C11, C25, Q13, Q14 | VCA pair, 3 ms before it opens | yes. **new (review)**: it closes with a fade, -40 dB in 4.5 ms, not a cut |
| C12, R99, IC-7, R100, C13 | its output, 5 Hz and 1.6 Hz | yes, corners fitted to the reference unit |
| C14-C19, R101-R106 | supplies | none |

## KLM-239, ensemble (page 6)

| Parts | Job | Atled |
|---|---|---|
| C1, R1, IC-1, R2-R5, C3, C4 | input, 12.2 kHz filter | yes; C1 (0.16 Hz) none |
| R6, R7, C5, C6, Q1, R8 | 14.7 kHz filter | yes |
| 2 x MN3004, VR1, R9-R12, C7, C8, D1, D2 and twins | two 256-step delays, bias | yes: 0.4 % distortion, linear range -4.3 to -11 V and 0.2 mV of noise, all from the data sheet |
| R13-R16, **C11**; R33-R36, **C24** | BBD output | **new**: solved as one network with the first filter section. The chip ends in a follower; its 1.5 dB insertion loss into 100k (Panasonic data sheet, p. 20-23) gives about 14k here [derived]: -3.4 dB on the delayed signal, -9 dB at 8 kHz |
| C12, R18-R24, C13-C16, Q2, Q3 and twins | two 14.7 kHz filters per line | yes; C12, C45 none (0.15 Hz) |
| 2 x 4046, C17, C31, R26, R27, R45, R46 | BBD clocks, 9 kHz per volt | yes, fitted to the ensemble's movement on unit C; 1M offset resistors lumped |
| 4069, R53-R58, C34-C36 / R64-R69, C37-C40, R75-R77 | 5.8 and 0.246 Hz three-phase oscillators | yes |
| IC-8, R59-R63, D5 / R70-R74, D6 | mix, diode-bent downswing | yes |
| R25, C44, R48-R51, C45, IC-2 | dry path at 2.6 kHz, sum at 4.8 kHz | yes; C29 (0.3 Hz) none |
| R80, R81, C2 | gain 2 falling to 1 | yes |
| C30 into KLM-237 | 2.06 Hz | **new** (was one lumped 4 Hz) |
| C9, C10, C18, C19, C22, C23, C32, C33, C42, C43, R17, R28, R78, R79 and twins | supplies | none |

The chip itself loses almost nothing in the treble (3 dB at 16.5 kHz with a 40 kHz clock, which is its sample and hold).

## KLM-235, controls and noise (page 7)

| Parts | Job | Atled |
|---|---|---|
| joystick, two 1S1555, VR6, R1, R2, VR1, VR2, SW1, SW2 | bend and depths | yes, dead zone included. **new (review)**: with the stick centred R2 hangs free, +0.7 dB on MG and noise |
| IC-1, C1, R5-R8, VR8 | modulation generator | yes; **new**: IC-1's input current makes a slow triangle rise for 42 % of its cycle, measured on six takes |
| R4, D1 | speed LED | none |
| R3, VR3 | vibrato depth | yes |
| Q3, Q4, C11, D2, R19-R24 | delayed vibrato, "from June production" | **new**, `Vib Delay`, off by default: the reference unit does not have it (vibrato is at full depth from the first instant on takes 49 and 78). R23 + R24 instead of R3: 6 % deeper. Trigger source [unsure] |
| Q1, R9, R10, C2, C3, Q2, R11, R12, C4 | noise | yes, white. C4 rolls off above 15 kHz at the earliest: 11 passages of two units fit white noise as well as any pole |
| C5, R13, R14, VR5, IC-2, C6, R15 | noise level | yes; for the audible noise the 3 Hz corners do nothing. **new (review)**: they do thin the joystick noise (C3's corner estimated) |
| R16, R17, C7 | joystick noise, low-pass 2.3 Hz | yes |
| C8 (10u), R18, half the joystick pot | removes what is slower than 3.3 Hz | **new** |
| VR4, VR7 | tune | yes |

## KLM-237, strings and outputs (page 8)

| Parts | Job | Atled |
|---|---|---|
| R1, R2, VR1 | octave balance | yes |
| R3-R5, VR4, C11, Q1, Q2, R6, R7, IC-1 | strings VCA | yes; **new**: its base current at the output. Its pair may be as asymmetric as the synthesizer's (0.3 per volt, fitted there); no recording shows it, so it is left symmetric |
| C1 (10u) | 4.9 Hz into the pair | **new** |
| C2, R8 | 0.5 Hz | none |
| R9-R13, C3-C5, VR5, VR6, IC-1 | equalizer | yes; HIGH checked on unit C within 1.5 dB |
| R15, R16, C12, D1, IC-2 | trigger level | **new**: Multiple is 1.2 dB louder than Single, and the release ends at 0 V instead of hanging one diode above |
| D3, D4, R17, R18, VR2, VR3, C7, IC-2 | attack and release | yes |
| R19-R22, C13, D2, Q3, Q4 | Multiple empties C7 for 8 ms | yes |
| R14, R100, C6, VR8, VR7, R26-R28, IC-3 | mixer, x3.9 | yes. **new (review)**: the sliders are loaded by 50k, strings 0.4 dB lower against the synthesizer. **new**: IC-3 clips at 13.5 V, before Volume |
| C8, R29, VR9 | volume, 1.6 Hz | yes |
| R23-R25, R30-R39, IC-3b, IC-4 | separate, low, high and headphone outputs | none: copies of the same signal |

## Against the recordings
Onsets of takes 77 and 78: with the drawn C62-C65 instead of the two time constants fitted before, and the review's points, the best fit
goes from 1.45 to 1.40, 0.95 to 0.49 and 1.25 to 1.31 (three notes, lower is better; the last is within the scatter of the search).
Twelve fitted presets, 25 windows: 1.80 dB before and after. Strings after the MN3004 data sheet, 3.4 to 8.5 kHz: 0.7 dB on
the passages once used for a fit, 1.6 dB on three held out, 1.3 dB on unit B (0.8, 1.9 and 2.1 with the fitted pole). Ensemble movement
on unit C: 0.5 dB (1.6 before); unit B moves less than the model, 2.0 dB (1.6 before): two machines differ. In the strings-only video the held
notes drop in six of nine moments where a key is added, as the droop predicts.

## What stays uncertain
1. MN3004 output impedance: derived from the typical insertion loss; a real chip may lose up to 4 dB.
2. Law of the audio-taper pots (Attack, Decay, Release). On unit C the strings attack near the end of its travel takes 2 s, about 4 s here.
3. Pinch-off of Q15, and which trigger line feeds the delayed-vibrato board.
4. Tolerances: each real chip and capacitor differs. The S10430 alone may vary from 350 to 650 uA.
