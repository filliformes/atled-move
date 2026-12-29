# Atled (module id `atled-move`)

Circuit model of the **Korg Delta DL-50** for Schwung (Ableton Move), `sound_generator`, plugin_api_v2, C. Author: Filliformes. MIT.

- `src/engine/delta.c/.h`: the instrument, host-independent, in volts, at 88.2 kHz. Read `docs/delta-research.md` and `docs/components.md` (every part of the manual, where it is, what stays uncertain) before changing a constant.
- `src/dsp/atled-move.c`: thin adapter. `src/dsp/presets.h`: presets. `src/dsp/ui_tables.h` and `src/module.json` are **generated**: edit `scripts/gen_ui.py` or `presets.h`, then `python -I scripts/gen_ui.py`.
- `src/dsp/usb_wheels.h`: reads a USB keyboard's bend and CC1 from MIDI_IN, because Move echoes only notes on the track's channel and Schwung 1.9.4 filters the rest by channel. Follows them only while the keyboard's notes reach Atled.
- Parameters are in panel units (0-10, -5..+5). Defaults live in both `RNG[]` (delta.c) and `gen_ui.py`: keep them equal.
- `volume`, `tune`, `width`, `drift`, `wheel`, `key_delay` are global: presets do not touch them. `key_delay` (the original's 7 ms) is off by default: it is felt when playing. The joystick has no knobs (a keyboard's wheels replace it); four presets still park it through DP_JOY_Y.

## Rules
- `CAL(i, x)` in delta.c is a fitting hook, plain `x` unless built with `-DTUNING`.
- Fidelity first: a constant comes from the schematic, an adjustment page, or a named recording. Mark anything else [unsure].
- It is paraphonic: one filter, one VCA per section. No velocity. The filter does not self-oscillate. These are not bugs.
- No malloc, locks or I/O in render. Release tag must equal `version` in module.json. CI on ubuntu-22.04.

## Tests (any gcc container, project mounted on /p)
**All of them: `tests/run.sh`** (Docker, and numpy on the host for the last three checks).
`tests/circuit.c` (each circuit part, measured), `tests/wheels.c` (bend, mod), `tests/fuzz.c`, `tests/guard.c` (recovers from a NaN), `tests/filter_probe.c` + `filter_check.py`, `tests/ui.c` + `check_ui.py`, `tests/presets.c` (levels), `tests/render.c` (offline renders, `bench`) + `basic_check.py`, `level_check.py`.

## Build
`./scripts/build.sh` then `./scripts/install.sh` (needs the Move on the network). Power-cycle after a module.json change.

## Status (2026-12-29)
Release 0.1.0 (dsp.so md5 edf250e0), on the Move and checked by hand there, wheels included. Not in the Schwung catalog yet.
`min_host_version` 1.9.0 is set in `gen_ui.py`; the catalog entry must have the same value, and `default_branch` `master`.
The full circuit: every part of the manual accounted for in `docs/components.md`.
44 presets, 12 fitted to takes of a real unit (`docs/reference-presets.md`).
`tests/device_bench.c` times the installed dsp.so there: 5.6 to 7.7 % of a block with 6 keys (all 44 presets, p99 9.5 %), idle 0.8 %. Approved by ear on the Move, 2026-12-28. The reference unit is gone: no new recordings possible.
`reference/` holds private recordings and the manual: never commit it.
