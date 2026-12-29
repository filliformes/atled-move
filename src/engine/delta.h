/* delta.h - Korg Delta DL-50 circuit model, host-independent core.
 * Author: Filliformes   License: MIT
 *
 * Parameters are in PANEL units (what is printed on the front panel):
 * sliders and knobs 0..10, bipolar knobs -5..+5, switches 0/1.
 * The circuit, with sources and derivations: docs/delta-research.md
 */
#ifndef DELTA_H
#define DELTA_H
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    /* SYNTHESIZER: signal generators, 0..10 */
    DP_SG16, DP_SG8, DP_SG4, DP_SG2, DP_NOISE,
    /* voltage controlled filter */
    DP_CUTOFF,        /* 0..10 */
    DP_RESO,          /* 0..10 */
    DP_EG_DEPTH,      /* -5..+5 */
    DP_FILTER_MODE,   /* 0 Lowpass, 1 Bandpass */
    DP_KBD_FOLLOW,    /* 0 Off, 1 On */
    /* envelope generator, 0..10 */
    DP_ATTACK, DP_DECAY, DP_SUSTAIN, DP_RELEASE,
    DP_VCA_MODE,      /* 0 EG, 1 Gate */
    DP_TRIG,          /* 0 Single, 1 Multiple */
    /* STRINGS */
    DP_OCT_BAL,       /* 0 = 16', 10 = 8' */
    DP_S_ATTACK, DP_S_RELEASE,   /* 0..10 */
    DP_S_TRIG,        /* 0 Single, 1 Multiple */
    DP_EQ_LOW, DP_EQ_HIGH,       /* -5..+5 */
    /* control section */
    DP_TUNE,          /* -100..+100 cents */
    DP_OCTAVE,        /* 0 Normal, 1 Up */
    DP_VIB_DEPTH, DP_MG_SPEED,   /* 0..10 */
    DP_FM_DEPTH, DP_FCM_DEPTH,   /* 0..10: joystick to pitch / to cutoff */
    DP_JOY_SG, DP_JOY_VCF,       /* 0 Off, 1 On */
    DP_JOY_X, DP_JOY_Y,          /* -5..+5; Y > 0 = MG, Y < 0 = noise. No knob: a few presets park the stick */
    /* volumes, 0..10 */
    DP_SYNTH_VOL, DP_STRINGS_VOL, DP_VOLUME,
    /* not on the DL-50; both 0 = the original */
    DP_WIDTH,         /* 0..10: spreads the two ensemble delay lines */
    DP_DRIFT,         /* 0..10: slow wander of the master clock */
    /* the delayed-vibrato board of later units (June production); 0 = without */
    DP_VIB_DELAY,
    /* 1 = the original's trigger delays, 7 ms and more from key to envelope; 0 = none */
    DP_KEY_DELAY,
    DP_COUNT
} delta_param_t;

typedef struct delta_engine delta_engine_t;

delta_engine_t *delta_create(float sample_rate);      /* the only allocation */
void  delta_destroy(delta_engine_t *e);
void  delta_reset(delta_engine_t *e);                 /* silence, keeps parameters */
void  delta_set(delta_engine_t *e, int param, float value);  /* clamps to range */
float delta_get(const delta_engine_t *e, int param);
void  delta_range(int param, float *min, float *max, float *def);
void  delta_snap(delta_engine_t *e);                  /* skip smoothing after a preset load */

void  delta_note_on(delta_engine_t *e, int note);     /* no velocity on a DL-50 */
void  delta_note_off(delta_engine_t *e, int note);
void  delta_all_off(delta_engine_t *e);               /* release every key */
void  delta_bend(delta_engine_t *e, float x);         /* -1..1, adds to DP_JOY_X */
void  delta_mod(delta_engine_t *e, float y);          /* -1..1, adds to DP_JOY_Y */

/* mono-compatible stereo, full scale +-1 */
void  delta_render(delta_engine_t *e, float *l, float *r, int frames);

#ifdef __cplusplus
}
#endif
#endif
