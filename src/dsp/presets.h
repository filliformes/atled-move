/* presets.h - Atled preset table.  Author: Filliformes   License: MIT
 *
 * A preset lists only what differs from the engine defaults (delta_range):
 *
 *     { "Name", SET({DP_CUTOFF, 4.5f}, {DP_RESO, 3}, END) },
 *
 * - Every SET() MUST finish with END ({-1, 0}).
 * - volume, tune, width, drift (and the adapter's wheel) are global: a preset
 *   never changes them, listing them here has no effect.
 * - Names: ASCII, no quotes or backslashes, unique.
 * - scripts/gen_ui.py reads the names to build the "preset" enum: run it after
 *   adding, renaming or reordering presets (the build fails on a count mismatch).
 */
#ifndef ATLED_PRESETS_H
#define ATLED_PRESETS_H
#include "../engine/delta.h"

typedef struct { int param; float value; } dp_set_t;
typedef struct { const char *name; const dp_set_t *set; } preset_t;

#define END {-1, 0.0f}
#define SET(...) (const dp_set_t[]){ __VA_ARGS__ }

static const preset_t PRESETS[] = {
    { "Init", SET(END) },
    /* a real DL-50, fitted to its owner's takes (track numbers of the session).
     * Method and errors: docs/reference-presets.md */
    { "04 Glide Synth", SET({DP_SG16,10}, {DP_SG8,8.3f}, {DP_CUTOFF,5.2f}, {DP_RESO,0.4f}, {DP_KBD_FOLLOW,0}, {DP_RELEASE,2}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "14 Lead Dark", SET({DP_SG16,10}, {DP_SG8,8.7f}, {DP_SG4,2.3f}, {DP_CUTOFF,2.9f}, {DP_RESO,3.3f}, {DP_VCA_MODE,1}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "14 Lead Open", SET({DP_SG16,10}, {DP_SG8,8.7f}, {DP_SG4,6.5f}, {DP_CUTOFF,4.5f}, {DP_RESO,3.3f}, {DP_VCA_MODE,1}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "14 Saw Bass", SET({DP_SG16,10}, {DP_SG8,8.3f}, {DP_SG4,6}, {DP_SG2,2}, {DP_CUTOFF,4.7f}, {DP_RESO,3.3f}, {DP_KBD_FOLLOW,0}, {DP_RELEASE,1}, {DP_SYNTH_VOL,9}, {DP_STRINGS_VOL,0}, END) },
    { "18 Drift Pad", SET({DP_SG16,10}, {DP_SG8,7.7f}, {DP_SG4,8.3f}, {DP_SG2,1.1f}, {DP_CUTOFF,2.7f}, {DP_RESO,3.5f}, {DP_ATTACK,1}, {DP_RELEASE,4}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,7}, {DP_STRINGS_VOL,0}, END) },
    { "33 Noise Hit", SET({DP_SG8,0}, {DP_NOISE,10}, {DP_CUTOFF,5.5f}, {DP_RESO,0.8f}, {DP_KBD_FOLLOW,0}, {DP_ATTACK,2.9f}, {DP_RELEASE,1.3f}, {DP_SYNTH_VOL,5}, {DP_STRINGS_VOL,0}, END) },
    { "45 Round Keys", SET({DP_SG16,9.4f}, {DP_SG8,10}, {DP_SG4,7}, {DP_CUTOFF,5.6f}, {DP_RESO,0}, {DP_KBD_FOLLOW,0}, {DP_RELEASE,3}, {DP_VIB_DEPTH,0.2f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,7}, {DP_STRINGS_VOL,0}, END) },
    { "49 Chords A", SET({DP_SG16,2.4f}, {DP_SG8,10}, {DP_SG4,3.4f}, {DP_CUTOFF,5.2f}, {DP_RESO,0.4f}, {DP_KBD_FOLLOW,0}, {DP_RELEASE,4}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "49 Chords B", SET({DP_SG8,10}, {DP_SG4,7.8f}, {DP_CUTOFF,5.2f}, {DP_RESO,0.8f}, {DP_KBD_FOLLOW,0}, {DP_RELEASE,4}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "77 Low Drone", SET({DP_SG16,10}, {DP_SG8,8.3f}, {DP_SG4,6.7f}, {DP_CUTOFF,4.2f}, {DP_RESO,2.9f}, {DP_KBD_FOLLOW,0}, {DP_VCA_MODE,1}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "77 Low Swell", SET({DP_SG16,10}, {DP_SG8,8.3f}, {DP_SG4,6.7f}, {DP_CUTOFF,7.9f}, {DP_RESO,2.9f}, {DP_KBD_FOLLOW,0}, {DP_EG_DEPTH,4.1f}, {DP_ATTACK,4.5f}, {DP_VCA_MODE,1}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "78 High Voice", SET({DP_SG16,10}, {DP_SG8,8.4f}, {DP_SG4,6.7f}, {DP_CUTOFF,4}, {DP_RESO,3.3f}, {DP_EG_DEPTH,1}, {DP_ATTACK,5.8f}, {DP_VCA_MODE,1}, {DP_VIB_DEPTH,1.1f}, {DP_MG_SPEED,0.1f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    /* strings */
    { "Delta Strings", SET({DP_SYNTH_VOL,0}, {DP_STRINGS_VOL,9}, {DP_OCT_BAL,5}, {DP_S_ATTACK,2.5f}, {DP_S_RELEASE,5}, {DP_EQ_LOW,1}, {DP_EQ_HIGH,2}, END) },
    { "Dark Cellos", SET({DP_SYNTH_VOL,0}, {DP_STRINGS_VOL,10}, {DP_OCT_BAL,1}, {DP_S_ATTACK,3.5f}, {DP_S_RELEASE,5.5f}, {DP_EQ_LOW,3}, {DP_EQ_HIGH,-2}, END) },
    { "Violins", SET({DP_SYNTH_VOL,0}, {DP_STRINGS_VOL,10}, {DP_OCT_BAL,9.5f}, {DP_S_ATTACK,2}, {DP_S_RELEASE,4.5f}, {DP_EQ_LOW,-3}, {DP_EQ_HIGH,4.5f}, END) },
    { "Slow Tide", SET({DP_SYNTH_VOL,0}, {DP_STRINGS_VOL,9.5f}, {DP_OCT_BAL,4}, {DP_S_ATTACK,5.5f}, {DP_S_RELEASE,8}, {DP_EQ_LOW,2}, {DP_EQ_HIGH,1}, END) },
    { "String Pluck", SET({DP_SYNTH_VOL,0}, {DP_STRINGS_VOL,9.5f}, {DP_OCT_BAL,6}, {DP_S_ATTACK,0}, {DP_S_RELEASE,2}, {DP_S_TRIG,1}, {DP_EQ_HIGH,4}, END) },
    { "Full Ensemble", SET({DP_SG16,5}, {DP_SG8,8}, {DP_SG4,6}, {DP_SG2,4}, {DP_CUTOFF,6.2f}, {DP_RESO,1}, {DP_ATTACK,4}, {DP_SUSTAIN,10}, {DP_RELEASE,5}, {DP_SYNTH_VOL,5}, {DP_STRINGS_VOL,7.5f}, {DP_S_ATTACK,2.5f}, {DP_S_RELEASE,5}, {DP_EQ_LOW,1}, {DP_EQ_HIGH,2}, END) },
    /* both sections */
    { "Brass & Strings", SET({DP_SG16,10}, {DP_SG8,7}, {DP_SG4,4.5f}, {DP_SG2,2.5f}, {DP_CUTOFF,6.4f}, {DP_RESO,2}, {DP_EG_DEPTH,1.6f}, {DP_ATTACK,3}, {DP_DECAY,6}, {DP_SUSTAIN,7}, {DP_RELEASE,3.5f}, {DP_SYNTH_VOL,8.5f}, {DP_STRINGS_VOL,5}, {DP_S_ATTACK,3}, {DP_S_RELEASE,5}, END) },
    { "Reso Rise", SET({DP_SG16,8}, {DP_SG8,8}, {DP_SG4,5}, {DP_SG2,3}, {DP_CUTOFF,6.8f}, {DP_RESO,8}, {DP_EG_DEPTH,3}, {DP_ATTACK,8}, {DP_DECAY,8}, {DP_SUSTAIN,6}, {DP_RELEASE,7}, {DP_SYNTH_VOL,7}, {DP_STRINGS_VOL,6}, {DP_S_ATTACK,4}, {DP_S_RELEASE,7}, END) },
    { "Organ Loft", SET({DP_SG16,8}, {DP_SG8,10}, {DP_SG4,7}, {DP_SG2,6}, {DP_CUTOFF,5.6f}, {DP_RESO,0}, {DP_VCA_MODE,1}, {DP_VIB_DEPTH,1}, {DP_MG_SPEED,3.8f}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,4}, {DP_S_ATTACK,0.5f}, {DP_S_RELEASE,1}, END) },
    { "Piano Strings", SET({DP_SG16,3}, {DP_SG8,9}, {DP_SG4,4}, {DP_CUTOFF,6.3f}, {DP_RESO,1}, {DP_EG_DEPTH,1.2f}, {DP_DECAY,8}, {DP_SUSTAIN,0}, {DP_RELEASE,4}, {DP_TRIG,1}, {DP_SYNTH_VOL,10}, {DP_STRINGS_VOL,4.5f}, {DP_S_ATTACK,4}, {DP_S_RELEASE,6}, END) },
    { "Glass Choir", SET({DP_SG16,0}, {DP_SG8,5}, {DP_SG4,8}, {DP_SG2,6}, {DP_CUTOFF,5.2f}, {DP_RESO,7}, {DP_FILTER_MODE,1}, {DP_ATTACK,5}, {DP_RELEASE,6}, {DP_SYNTH_VOL,7}, {DP_STRINGS_VOL,6}, {DP_OCT_BAL,8}, {DP_S_ATTACK,4}, {DP_S_RELEASE,6.5f}, {DP_EQ_HIGH,3}, END) },
    /* synthesizer */
    { "Sawtooth Stabs", SET({DP_SG16,10}, {DP_SG8,5}, {DP_SG4,2.6f}, {DP_SG2,1.4f}, {DP_CUTOFF,7}, {DP_RESO,3}, {DP_EG_DEPTH,2}, {DP_DECAY,5}, {DP_SUSTAIN,2}, {DP_RELEASE,2}, {DP_TRIG,1}, {DP_SYNTH_VOL,9.5f}, {DP_STRINGS_VOL,0}, END) },
    { "Poly Brass", SET({DP_SG16,9}, {DP_SG8,7}, {DP_SG4,4}, {DP_SG2,2}, {DP_CUTOFF,6.6f}, {DP_RESO,1.5f}, {DP_EG_DEPTH,2.4f}, {DP_ATTACK,2.5f}, {DP_DECAY,6}, {DP_SUSTAIN,7.5f}, {DP_RELEASE,2.5f}, {DP_SYNTH_VOL,9}, {DP_STRINGS_VOL,0}, END) },
    { "Clavi Funk", SET({DP_SG8,10}, {DP_SG4,3}, {DP_CUTOFF,6.5f}, {DP_RESO,6}, {DP_EG_DEPTH,1.8f}, {DP_DECAY,4}, {DP_SUSTAIN,1.5f}, {DP_RELEASE,1}, {DP_TRIG,1}, {DP_SYNTH_VOL,10}, {DP_STRINGS_VOL,0}, END) },
    { "Electric Keys", SET({DP_SG16,0}, {DP_SG8,10}, {DP_SG2,1.5f}, {DP_CUTOFF,5.4f}, {DP_RESO,1}, {DP_EG_DEPTH,0.8f}, {DP_DECAY,7.5f}, {DP_SUSTAIN,1}, {DP_RELEASE,3}, {DP_TRIG,1}, {DP_VIB_DEPTH,0.4f}, {DP_SYNTH_VOL,10}, {DP_STRINGS_VOL,0}, END) },
    { "Squelch Chords", SET({DP_SG16,8}, {DP_SG8,8}, {DP_CUTOFF,6.2f}, {DP_RESO,10}, {DP_EG_DEPTH,2.8f}, {DP_DECAY,6}, {DP_SUSTAIN,2}, {DP_RELEASE,4}, {DP_TRIG,1}, {DP_SYNTH_VOL,9}, {DP_STRINGS_VOL,0}, END) },
    { "Delta Bass", SET({DP_SG16,10}, {DP_SG8,5}, {DP_SG4,2}, {DP_CUTOFF,5.2f}, {DP_RESO,4}, {DP_EG_DEPTH,1.4f}, {DP_DECAY,5.5f}, {DP_SUSTAIN,3}, {DP_RELEASE,1.5f}, {DP_TRIG,1}, {DP_SYNTH_VOL,10}, {DP_STRINGS_VOL,0}, END) },
    { "Sub Pipe", SET({DP_SG16,10}, {DP_SG8,0}, {DP_CUTOFF,3.6f}, {DP_RESO,3}, {DP_VCA_MODE,1}, {DP_SYNTH_VOL,10}, {DP_STRINGS_VOL,0}, END) },
    { "Whistle Lead", SET({DP_SG8,3}, {DP_SG4,10}, {DP_CUTOFF,5}, {DP_RESO,9}, {DP_ATTACK,2}, {DP_RELEASE,3}, {DP_VIB_DEPTH,1.6f}, {DP_MG_SPEED,3.6f}, {DP_SYNTH_VOL,6.5f}, {DP_STRINGS_VOL,0}, END) },
    { "Harmonica", SET({DP_SG8,8}, {DP_SG4,6}, {DP_SG2,3}, {DP_CUTOFF,6}, {DP_RESO,5}, {DP_FILTER_MODE,1}, {DP_ATTACK,2.5f}, {DP_RELEASE,2}, {DP_VIB_DEPTH,1.2f}, {DP_MG_SPEED,3.4f}, {DP_SYNTH_VOL,10}, {DP_STRINGS_VOL,0}, END) },
    { "Bandpass Clav", SET({DP_SG16,8}, {DP_SG8,8}, {DP_SG4,4}, {DP_CUTOFF,6.4f}, {DP_RESO,8}, {DP_FILTER_MODE,1}, {DP_EG_DEPTH,1.5f}, {DP_DECAY,5}, {DP_SUSTAIN,2}, {DP_RELEASE,2}, {DP_TRIG,1}, {DP_SYNTH_VOL,10}, {DP_STRINGS_VOL,0}, END) },
    { "Reverse Filter", SET({DP_SG16,8}, {DP_SG8,8}, {DP_SG4,4}, {DP_CUTOFF,4.2f}, {DP_RESO,6}, {DP_EG_DEPTH,-1.4f}, {DP_ATTACK,3}, {DP_DECAY,7}, {DP_SUSTAIN,4}, {DP_RELEASE,6}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,3}, {DP_S_ATTACK,3}, {DP_S_RELEASE,6}, END) },
    { "Vox Tab", SET({DP_SG16,4}, {DP_SG8,10}, {DP_SG4,8}, {DP_SG2,8}, {DP_CUTOFF,7.2f}, {DP_RESO,2}, {DP_VCA_MODE,1}, {DP_VIB_DEPTH,1.4f}, {DP_MG_SPEED,4}, {DP_SYNTH_VOL,7.5f}, {DP_STRINGS_VOL,0}, END) },
    /* noise and joystick */
    { "Wind Machine", SET({DP_SG8,0}, {DP_NOISE,10}, {DP_CUTOFF,5}, {DP_RESO,9}, {DP_ATTACK,6}, {DP_RELEASE,8}, {DP_JOY_VCF,1}, {DP_FCM_DEPTH,4}, {DP_JOY_SG,0}, {DP_JOY_Y,-3}, {DP_SYNTH_VOL,4}, {DP_STRINGS_VOL,0}, END) },
    { "Surf", SET({DP_SG8,0}, {DP_NOISE,10}, {DP_CUTOFF,6.6f}, {DP_RESO,2}, {DP_EG_DEPTH,2}, {DP_ATTACK,8}, {DP_DECAY,9}, {DP_SUSTAIN,3}, {DP_RELEASE,9}, {DP_SYNTH_VOL,4}, {DP_STRINGS_VOL,0}, END) },
    { "Breath Strings", SET({DP_SG8,5}, {DP_SG4,5}, {DP_NOISE,3}, {DP_CUTOFF,5.6f}, {DP_RESO,6}, {DP_FILTER_MODE,1}, {DP_ATTACK,5}, {DP_RELEASE,6}, {DP_SYNTH_VOL,6}, {DP_STRINGS_VOL,8}, {DP_S_ATTACK,4}, {DP_S_RELEASE,6}, {DP_EQ_HIGH,2}, END) },
    { "Snare Key", SET({DP_SG16,3}, {DP_SG8,3}, {DP_NOISE,8}, {DP_CUTOFF,7.4f}, {DP_RESO,2}, {DP_EG_DEPTH,1.5f}, {DP_DECAY,4}, {DP_SUSTAIN,0}, {DP_RELEASE,3}, {DP_TRIG,1}, {DP_SYNTH_VOL,5}, {DP_STRINGS_VOL,0}, END) },
    { "Wobble Pad", SET({DP_SG16,6}, {DP_SG8,8}, {DP_SG4,4}, {DP_CUTOFF,5.6f}, {DP_RESO,6}, {DP_ATTACK,4}, {DP_RELEASE,6}, {DP_JOY_SG,0}, {DP_JOY_VCF,1}, {DP_FCM_DEPTH,8}, {DP_JOY_Y,5}, {DP_MG_SPEED,1.5f}, {DP_SYNTH_VOL,7}, {DP_STRINGS_VOL,6}, {DP_S_ATTACK,4}, {DP_S_RELEASE,6}, END) },
    { "Broken Tape", SET({DP_SG16,4}, {DP_SG8,8}, {DP_CUTOFF,5.6f}, {DP_RESO,2}, {DP_ATTACK,2}, {DP_RELEASE,6}, {DP_FM_DEPTH,1}, {DP_JOY_Y,-2}, {DP_SYNTH_VOL,7}, {DP_STRINGS_VOL,7}, {DP_S_ATTACK,2.5f}, {DP_S_RELEASE,6}, {DP_EQ_HIGH,-2}, END) },
    { "Alarm", SET({DP_SG8,10}, {DP_SG4,10}, {DP_CUTOFF,7}, {DP_RESO,5}, {DP_VCA_MODE,1}, {DP_FM_DEPTH,10}, {DP_JOY_Y,5}, {DP_MG_SPEED,1}, {DP_SYNTH_VOL,8}, {DP_STRINGS_VOL,0}, END) },
    { "Frozen Lake", SET({DP_SG16,0}, {DP_SG8,3}, {DP_SG4,6}, {DP_SG2,8}, {DP_CUTOFF,4.6f}, {DP_RESO,9}, {DP_EG_DEPTH,-0.6f}, {DP_ATTACK,7}, {DP_DECAY,9}, {DP_SUSTAIN,5}, {DP_RELEASE,9}, {DP_SYNTH_VOL,7}, {DP_STRINGS_VOL,7}, {DP_OCT_BAL,9}, {DP_S_ATTACK,6}, {DP_S_RELEASE,8.5f}, {DP_EQ_LOW,-2}, {DP_EQ_HIGH,2}, END) },
};

#define PRESET_COUNT ((int)(sizeof PRESETS / sizeof PRESETS[0]))
#endif
