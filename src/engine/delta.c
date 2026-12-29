/* delta.c - Korg Delta DL-50 circuit model.
 * Author: Filliformes   License: MIT
 *
 * Every constant below that carries a part number (R118, C21, ...) was read off
 * the DL-50 service manual, late revision. Derivations, and the few values that
 * the manual does not give, are in docs/delta-research.md.
 * Internal signals are in volts. The audio path runs at twice the host rate.
 */
#include "delta.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define PI_F      3.14159265358979f
#define TWO_PI    6.28318530717959f
#define CT        16              /* control tick, in oversampled samples (0.18 ms) */
#define NOTES     128
#define NBITS     16
#define VBE       0.55f
#define VT        0.02655f        /* 35 C inside the case */
#define OCT_V     (VT * 0.693147f)/* volts per octave at the expo pair Q12 */

/* ---- calibration: what the schematic does not state ---------------------- */
#define SG_VPP    1.5f            /* one square at the mixer; 0.55 V mark, p. 6 */
#ifndef NOISE_V
#define NOISE_V   5.1f            /* rms, 0-22 kHz: 3 Vpp out at mid cutoff, adjustment 6 */
#endif
/* fitting hook: CAL(i, x) is just x in the shipped build */
#ifdef TUNING
float delta_cal[16] = {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
#define CAL(i, x) ((x) * delta_cal[i])
#else
#define CAL(i, x) (x)
#endif
#define KEY_DC    CAL(0, 1.2f)    /* DC of the keyer's unipolar squares, re their half swing */
#define VCA_FEED  CAL(1, -0.11f)  /* base current of the VCA pair at its output, volts */
#define VCA_ASYM  CAL(6, 0.3f)    /* per volt, imperfect match of the VCA pair: sum and
                                   * difference tones of two keys, 28 to 34 dB down */
/* S10430 keyer (AMI 1980 catalogue, p. 3.62-3.65): a P-channel gate in its resistive
 * region between V_KEY (5 V below V_SS) and the pitch output. Threshold 2 V and the
 * square law give 51 % of the -25 V current at -15 V (sheet: 50 to 75 %) and nothing
 * at -1 V. In the DL-50 a pressed key charges to 13.6 V. */
#define KEY_VEN   13.6f
#define KEY_VT    2.0f
#define KEY_VDS   5.0f
#define KEY_DROOP 0.2475f         /* V per key on R228..R231 (3.3k), mean of a 150 uA square */
#ifndef BBD_HZ_V
#define BBD_HZ_V  9000.0f         /* 4046 clock, Hz per volt: fitted to the ensemble's movement, unit C */
#endif
#define BBD_VTH   1.5f
#define BBD_NOISE 0.57e-3f         /* 0.2 mV rms, A-weighted, near 54 kHz (data sheet) */
#ifndef BBD_ROUT
#define BBD_ROUT  13.7e3f         /* MN3004 follower, from its 1.5 dB insertion loss */
#endif
#ifndef LFO_AMP
#define LFO_AMP   1.8f            /* 4069 swing on its 5 V supply, V peak: fitted with it */
#endif
#define LFO_FAST  5.8f            /* clipped 4069 ring, simulated; strings-only video: 5.7-5.9 */
#define LFO_SLOW  0.246f
#define RESO_KMAX 1.265f          /* VR12 set by adjustment 5 (0.65 per cycle) */
#define FC_CENTRE 1475.0f         /* pole Hz at mid cutoff: 1 kHz ring, same page */
#define FC_LIMIT  22400.0f        /* R71 starves the OTAs */
#ifndef KEY_T16
#define KEY_T16   0.155f          /* 3.3k x C62 47u */
#define KEY_TO    0.033f          /* 3.3k x C63..C65 10u */
#endif
#define VCA_R     680000.0f       /* R97 + VR14 as trimmed */
#define STR_GAIN  4.0f            /* VR4 set by adjustment 4: 0.8 Vpp */
#define OUT_GAIN  0.102f          /* volts to full scale: one key as loud as before the sliders were loaded */

static inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
static inline float maxf(float a, float b) { return a > b ? a : b; }

static inline float ftanh(float x) {
    if (x > 4.0f) x = 4.0f; else if (x < -4.0f) x = -4.0f;
    float q = x * x;
    float y = x * (10395.0f + q * (1260.0f + q * 21.0f)) /
              (10395.0f + q * (4725.0f + q * (210.0f + q)));
    return y > 1.0f ? 1.0f : (y < -1.0f ? -1.0f : y);
}
/* tanh(x)/x */
static inline float tanhc(float x) {
    float q = x * x;
    if (q > 16.0f) { float a = fabsf(x); return 1.0f / a; }
    return (10395.0f + q * (1260.0f + q * 21.0f)) /
           (10395.0f + q * (4725.0f + q * (210.0f + q)));
}
static inline uint32_t xs32(uint32_t *s) {
    uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x;
}
static inline float rnd(uint32_t *s) { return (float)(int32_t)xs32(s) * (1.0f / 2147483648.0f); }

/* ---- band-limited step: cubic B-spline residual, 2 samples late ---------- */
static inline float blep4(float t) {
    if (t <= -2.0f || t >= 2.0f) return 0.0f;
    if (t < -1.0f) { float u = 2.0f + t; u *= u; return u * u * (1.0f / 24.0f); }
    float t2 = t * t, t3 = t2 * t, t4 = t2 * t2;
    if (t < 0.0f) return 0.5f + t * (2.0f / 3.0f) - t3 * (1.0f / 3.0f) - t4 * 0.125f;
    if (t < 1.0f) return -0.5f + t * (2.0f / 3.0f) - t3 * (1.0f / 3.0f) + t4 * 0.125f;
    float u = 2.0f - t; u *= u; return -u * u * (1.0f / 24.0f);
}
typedef struct { float h1, h2, a[4]; } step_t;   /* delayed level + corrections */
static inline void step_add(step_t *s, float h, float f) {
    s->a[0] += h * blep4(f - 2.0f); s->a[1] += h * blep4(f - 1.0f);
    s->a[2] += h * blep4(f);        s->a[3] += h * blep4(f + 1.0f);
}
static inline float step_out(step_t *s, float level) {
    float y = s->h2 + s->a[0];
    s->h2 = s->h1; s->h1 = level;
    s->a[0] = s->a[1]; s->a[1] = s->a[2]; s->a[2] = s->a[3]; s->a[3] = 0.0f;
    return y;
}

/* ---- linear sections ----------------------------------------------------- */
typedef struct { float b0, b1, b2, a1, a2; } bqc_t;
typedef struct { float z1, z2; } bqs_t;
static bqc_t bq_lp(float f0, float Q, float sr) {
    bqc_t c; float K = tanf(PI_F * f0 / sr), n = 1.0f / (1.0f + K / Q + K * K);
    c.b0 = K * K * n; c.b1 = 2.0f * c.b0; c.b2 = c.b0;
    c.a1 = 2.0f * (K * K - 1.0f) * n; c.a2 = (1.0f - K / Q + K * K) * n;
    return c;
}
static inline float bq(const bqc_t *c, bqs_t *s, float x) {
    float y = c->b0 * x + s->z1;
    s->z1 = c->b1 * x - c->a1 * y + s->z2;
    s->z2 = c->b2 * x - c->a2 * y;
    return y;
}
/* one-pole low-pass, trapezoidal: g = tan(pi f/sr); returns the LP */
static inline float lp1(float *z, float G, float x) {
    float v = (x - *z) * G, y = v + *z; *z = y + v; return y;
}

/* ---- engine -------------------------------------------------------------- */
typedef struct { bqs_t f1, f2; float buf[256]; int pos; float ph, held; step_t st; float rc; } bbd_t;
typedef struct { float dry, sum, shelf, hp, sA, sB, sC, c1; } schain_t;   /* strings, after the BBDs */

typedef struct { int t, out; } dly_t;   /* a comparator behind an RC: late on, late off */

typedef struct {
    double   ph;             /* 0..1 within the current half cycle */
    uint32_t cnt;            /* half cycles; bit k is the square k octaves down */
    float ws[NBITS], wt[NBITS], ds[NBITS], dt[NBITS];
    float ls, lt, gs, gt;    /* levels and their slopes */
    int kmin, kmax, on;
} pc_t;

struct delta_engine {
    float sr, fs2, dtc;
    float p[DP_COUNT], sm[DP_COUNT];
    float bend, mod;
    uint32_t rng;

    uint8_t held[NOTES];
    float   env[NOTES], amp[NOTES];
    uint8_t act[NOTES]; int nact;
    int nheld, fresh, legato; float newkey;                /* C2 of KLM-236, volts: the new-key pulse */
    float kbd_v, kbd_sm, kbd_c, kbd_on;     /* C4's target, C4, C1, time since a key went down */
    dly_t ds, dt;                           /* trigger of the synthesizer and of the strings */
    float trv;                              /* C12 of KLM-237 */

    pc_t pc[12];
    step_t os, ot;
    float wsyn[4], wstr[4], wnoise;
    float x16, xo;                          /* droop of the pitch outputs: C62, C63..C65 */
    float ths, dths, tht, dtht;
    double pitch, pitch_t;

    float mg; int mgdir; float noise_lf, noise_c8, nz[3], vibd, drift, drift_t; int drift_n;

    float eg; int eg_att, gate_was;
    float vb1, cv1, cv1d, seg, vb2, cv2, cv2d;

    float c1, c2, c3, c4, G, dG, K, kbp, bp; int bpm;
    float x[4];

    bqc_t q1, q2, q3; bqs_t p1, p2;
    float in1, in2, in3;
    bbd_t bb[2]; float lfs, lff;
    schain_t cm, cs;
    float gdry, gsum, gshelf, ghp, gbbd, abbd; bqc_t q4;
    /* EQ coefficients */
    float eGa, eGb, eka, ekb, eha, ehb, ehw, ehd, eden;

    float vsyn, dvsyn, vstr, dvstr, vout, dvout, wid;
    float o1, o2, o3, go1, go2, gc1;        /* C12, C13, C8 at the output; C1 of the strings VCA */
    float hL[32], hR[32]; int hp;
    int quiet;
};

static const struct { float lo, hi, def; } RNG[DP_COUNT] = {
    [DP_SG16]={0,10,0},[DP_SG8]={0,10,8},[DP_SG4]={0,10,0},[DP_SG2]={0,10,0},[DP_NOISE]={0,10,0},
    [DP_CUTOFF]={0,10,6},[DP_RESO]={0,10,2},[DP_EG_DEPTH]={-5,5,0},[DP_FILTER_MODE]={0,1,0},[DP_KBD_FOLLOW]={0,1,1},
    [DP_ATTACK]={0,10,0},[DP_DECAY]={0,10,5},[DP_SUSTAIN]={0,10,10},[DP_RELEASE]={0,10,3},[DP_VCA_MODE]={0,1,0},[DP_TRIG]={0,1,0},
    [DP_OCT_BAL]={0,10,5},[DP_S_ATTACK]={0,10,2},[DP_S_RELEASE]={0,10,4},[DP_S_TRIG]={0,1,0},[DP_EQ_LOW]={-5,5,0},[DP_EQ_HIGH]={-5,5,0},
    [DP_TUNE]={-100,100,0},[DP_OCTAVE]={0,1,0},[DP_VIB_DEPTH]={0,10,0},[DP_MG_SPEED]={0,10,4},[DP_FM_DEPTH]={0,10,3},[DP_FCM_DEPTH]={0,10,0},
    [DP_JOY_SG]={0,1,1},[DP_JOY_VCF]={0,1,0},[DP_JOY_X]={-5,5,0},[DP_JOY_Y]={-5,5,0},
    [DP_SYNTH_VOL]={0,10,8},[DP_STRINGS_VOL]={0,10,8},[DP_VOLUME]={0,10,8},[DP_WIDTH]={0,10,0},[DP_DRIFT]={0,10,0},[DP_VIB_DELAY]={0,1,0},[DP_KEY_DELAY]={0,1,0},
};
/* AY-3-0214 divisors, C to B */
static const int TOS[12] = {478,451,426,402,379,358,338,319,301,284,268,253};

/* half-band FIR, 31 taps (Kaiser, -80 dB): non-zero odd taps from the centre */
static float HB[8];
static void hb_init(void) {
    /* values are the same for every instance */
    float sum = 0.0f, t[8];
    for (int i = 0; i < 8; i++) {
        int n = 2 * i + 1;
        float s = sinf(PI_F * 0.5f * n) / (PI_F * n), r = n / 16.0f, a = 7.8f * sqrtf(1.0f - r * r), b = 7.8f;
        float I = 1.0f, J = 1.0f, k = 1.0f, l = 1.0f;
        for (int m = 1; m < 24; m++) { k *= (a * 0.5f / m) * (a * 0.5f / m); I += k; l *= (b * 0.5f / m) * (b * 0.5f / m); J += l; }
        t[i] = s * I / J; sum += t[i];
    }
    for (int i = 0; i < 8; i++) HB[i] = t[i] * 0.25f / sum;
}

/* audio-taper pot: 15 % of the track at mid travel */
static float taper(float k) { return (powf(32.1f, clampf(k * 0.1f, 0, 1)) - 1.0f) / 31.1f; }

/* ---- mixers: the resistor networks, solved -------------------------------- */
static void calc_mixer(delta_engine_t *e) {
    /* R51..R65 feed the WIPERS of five 100k sliders whose tops are the bus, so
     * the sliders load each other. 620k resistors leak 3 % of the octave above. */
    static const int P[4] = {DP_SG16, DP_SG8, DP_SG4, DP_SG2};
    float I[4] = {0,0,0,0}, In, G = 0.0f;
    for (int i = 0; i < 4; i++) {
        float x = clampf(e->sm[P[i]] * 0.1f, 0.0005f, 0.9995f);
        float gs = 1/20.0f, gx = i < 3 ? 1/620.0f : 0.0f, gn = gs + gx + 1.0f / (x * 100.0f);
        float rb = 1.0f / gn + (1.0f - x) * 100.0f, k = 1.0f / (gn * rb);
        I[i] += gs * k; if (i < 3) I[i + 1] += gx * k; G += 1.0f / rb;
    }
    float x = clampf(e->sm[DP_NOISE] * 0.1f, 0.0005f, 0.9995f), gn = 1/20.0f + 1.0f / (x * 100.0f);
    float rb = 1.0f / gn + (1.0f - x) * 100.0f; In = (1/20.0f) / (gn * rb); G += 1.0f / rb;
    for (int i = 0; i < 4; i++) e->wsyn[i] = I[i] / G * SG_VPP * 0.5f;
    e->wnoise = In / G * NOISE_V * 1.7320508f * 1.41421356f;      /* uniform noise, twice the band */

    /* strings: two staircase busses into VR1, whose wiper is grounded */
    static const float g16[4] = {1/20.0f, 1/39.0f, 1/75.0f, 1/150.0f}, g8[4] = {0, 1/20.0f, 1/36.0f, 1/68.0f};
    float b = clampf(e->sm[DP_OCT_BAL] * 0.1f, 0.0005f, 0.9995f), S16 = 0.1f, S8 = 0.1f;
    for (int i = 0; i < 4; i++) { S16 += g16[i]; S8 += g8[i]; }
    S16 += 1.0f / ((1.0f - b) * 10.0f); S8 += 1.0f / (b * 10.0f);
    float m = 0.1f / 2.1f, a11 = S16 - m, a22 = S8 - m, det = a11 * a22 - m * m;
    for (int i = 0; i < 4; i++) {
        float v16 = (g16[i] * a22 + m * g8[i]) / det, v8 = (g8[i] * a11 + m * g16[i]) / det;
        e->wstr[i] = (v16 + v8) / 2.1f * SG_VPP * 0.5f;
    }
}

/* Baxandall EQ of KLM-237, the op-amp taken as ideal */
static void calc_eq(delta_engine_t *e) {
    float T = 1.0f / e->fs2, l = clampf(0.5f + e->sm[DP_EQ_LOW] * 0.1f, 0.002f, 0.998f);
    float h = clampf(0.5f + e->sm[DP_EQ_HIGH] * 0.1f, 0.002f, 0.998f), g = 1.0f / 47e3f;
    float Ra = 10e3f + (1.0f - l) * 100e3f, Rb = 10e3f + l * 100e3f, k = T / (2.0f * 5.6e-9f);
    e->eka = 1.0f / (1.0f + k * (g + 1.0f / Ra)); e->eGa = k * g;
    e->ekb = 1.0f / (1.0f + k * (g + 1.0f / Rb)); e->eGb = k * g;
    float rc = 3.3e3f + T / (2.0f * 1.2e-9f);         /* R10 + C3 as seen by one step */
    float ga = 1.0f / ((1.0f - h) * 100e3f), gb = 1.0f / (h * 100e3f), gw = ga + gb + 1.0f / rc;
    e->eha = ga / (gw * rc); e->ehb = gb / (gw * rc);
    e->ehw = -(ga + gb) / (gw * rc); e->ehd = T / 1.2e-9f;
    e->eden = -1.0f / (g * (1.0f - e->ekb * e->eGb) + e->ehb);
}
static inline float eq_tick(const delta_engine_t *e, schain_t *s, float in) {
    const float g = 1.0f / 47e3f;
    float va = (s->sA + e->eGa * in) * e->eka;
    float i0 = g * (in - va) - g * e->ekb * s->sB + e->eha * in + e->ehw * s->sC;
    float out = i0 * e->eden;
    float vb = (s->sB + e->eGb * out) * e->ekb;
    float ih = e->eha * in + e->ehb * out + e->ehw * s->sC;
    s->sA = 2.0f * va - s->sA; s->sB = 2.0f * vb - s->sB; s->sC += e->ehd * ih;
    return out;
}

/* ---- keyboard ------------------------------------------------------------- */
static void kbd_update(delta_engine_t *e) {
    /* eight busses of half an octave, 1 V apart, the highest pressed one wins;
     * the FET holds the last value when every key is up */
    for (int n = NOTES - 1; n >= 0; n--) if (e->held[n]) {
        int k = n - 36; if (k == 48) k = 47;
        e->kbd_v = 8.0f - floorf(k / 6.0f);
        return;
    }
}
static int fold(int n) { while (n > 107) n -= 12; return n < 0 ? 0 : n; }

void delta_note_on(delta_engine_t *e, int note) {
    if (note < 0 || note > 127) return;
    note = fold(note);
    if (e->held[note]) return;
    e->fresh = 1; e->legato = e->nheld > 0;
    e->newkey += 0.543f;                        /* 3 mA more through R36 || R37 */
    e->held[note] = 1; e->nheld++;
    if (!e->act[note]) { e->act[note] = 1; e->nact++; e->env[note] = 0.0f; e->amp[note] = 0.0f; }
    e->quiet = 0;
    kbd_update(e);
}
void delta_note_off(delta_engine_t *e, int note) {
    if (note < 0 || note > 127) return;
    note = fold(note);
    if (!e->held[note]) return;
    e->held[note] = 0; e->nheld--;
    e->newkey -= 0.543f;
    kbd_update(e);
}
void delta_all_off(delta_engine_t *e) {
    memset(e->held, 0, sizeof e->held); e->nheld = 0; e->newkey = 0; e->fresh = 0;
}
void delta_bend(delta_engine_t *e, float x) { e->bend = clampf(x, -1, 1); }
void delta_mod(delta_engine_t *e, float y) { e->mod = clampf(y, -1, 1); }

/* ---- parameters ----------------------------------------------------------- */
void delta_range(int i, float *lo, float *hi, float *def) {
    if (i < 0 || i >= DP_COUNT) return;
    if (lo) *lo = RNG[i].lo;
    if (hi) *hi = RNG[i].hi;
    if (def) *def = RNG[i].def;
}
void delta_set(delta_engine_t *e, int i, float v) {
    if (i < 0 || i >= DP_COUNT || !(v > -1e6f && v < 1e6f)) return;
    e->p[i] = clampf(v, RNG[i].lo, RNG[i].hi);
}
float delta_get(const delta_engine_t *e, int i) { return i < 0 || i >= DP_COUNT ? 0.0f : e->p[i]; }

static void control(delta_engine_t *e, int snap);

void delta_reset(delta_engine_t *e) {
    delta_all_off(e);
    memset(e->act, 0, sizeof e->act); e->nact = 0;
    memset(e->env, 0, sizeof e->env); memset(e->amp, 0, sizeof e->amp);
    e->c1 = e->c2 = e->c3 = e->c4 = 0; memset(e->x, 0, sizeof e->x);
    memset(e->bb, 0, sizeof e->bb); memset(&e->cm, 0, sizeof e->cm); memset(&e->cs, 0, sizeof e->cs);
    memset(&e->os, 0, sizeof e->os); memset(&e->ot, 0, sizeof e->ot);
    memset(&e->p1, 0, sizeof e->p1); memset(&e->p2, 0, sizeof e->p2);
    memset(e->hL, 0, sizeof e->hL); memset(e->hR, 0, sizeof e->hR);
    e->in1 = e->in2 = e->in3 = 0;
    e->o1 = e->o2 = e->o3 = e->x16 = e->xo = 0;
    e->ths = e->tht = e->dths = e->dtht = 0;
    e->ds.t = e->ds.out = e->dt.t = e->dt.out = 0;
    e->trv = -VBE; e->kbd_on = 0; e->vibd = 0; e->noise_c8 = 0; memset(e->nz, 0, sizeof e->nz);
    e->mg = e->noise_lf = e->drift = e->drift_t = 0; e->kbd_c = e->kbd_sm = 0; e->pitch = e->pitch_t = 1.0;
    e->eg = e->seg = e->vb1 = e->vb2 = e->cv1 = e->cv2 = e->cv1d = e->cv2d = 0;
    e->eg_att = e->gate_was = 0;
    for (int i = 0; i < 12; i++) {
        pc_t *c = &e->pc[i];
        memset(c->ws, 0, sizeof c->ws); memset(c->wt, 0, sizeof c->wt);
        memset(c->ds, 0, sizeof c->ds); memset(c->dt, 0, sizeof c->dt);
        c->ls = c->lt = c->gs = c->gt = 0; c->on = 0;
        if (!(c->ph >= 0.0 && c->ph < 1.0)) c->ph = 0.0;
    }
    e->quiet = 1 << 20;
    delta_snap(e);
}
void delta_snap(delta_engine_t *e) {
    memcpy(e->sm, e->p, sizeof e->sm);
    calc_mixer(e); calc_eq(e);
    control(e, 1);
}

/* MN3004 output, R13-R16, C11 and the first filter section (R19, R20, C13, C14), solved as
 * one network: they load each other. The chip ends in a P-channel follower. Its data sheet
 * gives an insertion loss of 1.5 dB into 100k, so 1/gm is 19k there and about 14k at the
 * higher current of the DL-50, where it also feeds R14 through the 2.2k resistors. */
static void bbd_output(delta_engine_t *e) {
    const double x = CAL(7, BBD_ROUT) + 2.2e3, RL = 33.8e3, R = 12e3, Ca = 1.2e-9, Cb = 680e-12, C = 2.2e-9;
    const double g = 1.0 + x / RL, a1 = (x * C + 2.0 * R * Cb * g + x * Cb) / g;
    const double a2 = (R * R * Ca * Cb * g + 2.0 * R * Cb * x * C + x * R * Ca * Cb) / g, a3 = R * R * Ca * Cb * x * C / g;
    double s = -1.0 / a1;                          /* the real root of 1 + a1 s + a2 s2 + a3 s3 */
    for (int i = 0; i < 40; i++) s -= (1.0 + s * (a1 + s * (a2 + s * a3))) / (a1 + s * (2.0 * a2 + s * 3.0 * a3));
    const double w = -s, b2 = a3 * w, b1 = a1 - 1.0 / w;     /* what is left: 1 + b1 s + b2 s2 */
    float t = tanf((float)w * 0.5f / e->fs2);
    e->gbbd = t / (1.0f + t);
    e->q4 = bq_lp((float)(1.0 / (TWO_PI * sqrt(b2))), (float)(sqrt(b2) / b1), e->fs2);
    e->abbd = (float)(1.0 / g);
}

delta_engine_t *delta_create(float sr) {
    delta_engine_t *e = (delta_engine_t *)calloc(1, sizeof *e);
    if (!e) return NULL;
    hb_init();
    e->sr = sr; e->fs2 = 2.0f * sr; e->dtc = CT / e->fs2; e->rng = 0x1d50c0deu;
    e->pitch = e->pitch_t = 1.0; e->mgdir = 1;
    for (int i = 0; i < DP_COUNT; i++) e->p[i] = RNG[i].def;
    for (int i = 0; i < 12; i++) { e->pc[i].ph = 0.5 + 0.49 * rnd(&e->rng); e->pc[i].cnt = xs32(&e->rng); }
    /* ensemble input: IC-1 (64k/47k, 470p/120p) then Q1 (12k/12k, 1200p/680p);
     * after each BBD the Q1 section twice */
    e->q1 = bq_lp(12220.0f, 0.978f, e->fs2);
    e->q2 = bq_lp(14680.0f, 0.664f, e->fs2);
    e->q3 = e->q2;
    bbd_output(e);
#define G1(f) ({ float g_ = tanf(PI_F * (f) / e->fs2); g_ / (1.0f + g_); })
    e->gdry   = G1(2575.0f);          /* R25||R48, C44 */
    e->gsum   = G1(4823.0f);          /* R51, C45 */
    e->gshelf = G1(1326.0f);          /* R81, C2: gain 2 falling to 1 */
    e->ghp    = G1(2.06f);            /* C30 10u into R3 + R4 of KLM-237 */
    e->gc1    = G1(4.9f);             /* C1 10u into the pair: C12's fitted corner, scaled */
    e->go1    = G1(CAL(4, 5.1f));             /* C12 47u into the pair's 1.2k */
    e->go2    = G1(CAL(5, 5.3f));             /* C13 / C6 and C8: 10u into 10k */
    delta_reset(e);
    return e;
}
void delta_destroy(delta_engine_t *e) { free(e); }

/* ---- control tick ---------------------------------------------------------- */
static float vca_cv(float *vb, float v, float dt, float full) {
    /* C25 at the base of the pair, fed through R97 + VR14, emptied by the junctions, whose
     * current is the gain: 3 ms before it opens, and a short fade, not a cut, when it closes */
    const float a = dt / (VCA_R * 0.0492e-6f), q = full * a;
    float x = *vb;
    for (int i = 0; i < 4; i++) {                 /* implicit step, Newton */
        float y = q * expf((x - VBE) * (1.0f / VT));
        x -= (x - *vb - a * (v - x) + y) / (1.0f + a + y * (1.0f / VT));
        if (x > VBE + 0.05f) x = VBE + 0.05f;
    }
    *vb = x;
    float g = expf((x - VBE) * (1.0f / VT));
    return g > 1e-5f ? g : 0.0f;
}

static int late(dly_t *d, int in, int on, int off) {
    if (in == d->out) d->t = 0;
    else if (++d->t >= (in ? on : off)) { d->out = in; d->t = 0; }
    return d->out;
}
/* one keyer: ven = key capacitor, x = droop of the pitch output, both volts below V_SS;
 * 1 = a single key held */
static inline float keyer(float ven, float x) {
    float ov = ven - x - KEY_VT, ds = KEY_VDS - x;
    if (ov <= 0.0f || ds <= 0.0f) return 0.0f;
    return (ov < ds ? 0.5f * ov * ov : ds * (ov - 0.5f * ds)) * (1.0f / 42.6596f);
}

/* a 10k linear pot, rs in front, its wiper loaded by 50k */
static inline float slider(float k, float rs) {
    float x = k * 0.1f, rb = x * 10.0f; rb = rb * 50.0f / (rb + 50.0f);
    return rb / (rb + 10.0f * (1.0f - x) + rs);
}

static void control(delta_engine_t *e, int snap) {
    const float dt = e->dtc;
    const float *p = e->sm;

    /* knob smoothing, 8 ms */
    int mix = 0, eq = 0;
    float a = 1.0f - expf(-dt / 0.008f);
    for (int i = 0; i < DP_COUNT; i++) {
        float d = e->p[i] - e->sm[i];
        if (d == 0.0f) continue;
        e->sm[i] = fabsf(d) < 1e-3f ? e->p[i] : e->sm[i] + a * d;
        if (i <= DP_NOISE || i == DP_OCT_BAL) mix = 1;
        if (i == DP_EQ_LOW || i == DP_EQ_HIGH) eq = 1;
    }
    if (mix) calc_mixer(e);
    if (eq) calc_eq(e);

    /* modulation generator: Schmitt + integrator, +-2.97 V, 0.72 to 16 Hz */
    /* IC-1's input current (0.26 uA through R6) helps one slope and slows the other: at the
     * slowest speed it rises for 42 % of the cycle on every take of the reference unit */
    float mgi = 0.0449f + 0.9551f * p[DP_MG_SPEED] * 0.1f + (e->mgdir > 0 ? 0.0087f : -0.0087f);
    e->mg += e->mgdir * 4.0f * 16.1f * mgi * dt;
    if (e->mg > 1.0f) { e->mg = 2.0f - e->mg; e->mgdir = -1; }
    if (e->mg < -1.0f) { e->mg = -2.0f - e->mg; e->mgdir = 1; }
    float mgv = 2.97f * e->mg;
    /* noise through IC-2: gain 100, 2.34 Hz corner (R17, C7): a random wander */
    float wc = TWO_PI * 2.34f * dt;
    float nw = rnd(&e->rng) * 5.9f * 1.7320508f * sqrtf(2.0f / wc);
    static const float NC[3] = {1.69f, 2.1f, 2.5f};      /* C5, C6; C3 estimated [unsure] */
    for (int i = 0; i < 3; i++) { e->nz[i] += (nw - e->nz[i]) * TWO_PI * NC[i] * dt; nw -= e->nz[i]; }
    e->noise_lf += wc * (nw - e->noise_lf);
    e->noise_lf = clampf(e->noise_lf, -13.0f, 13.0f);
    e->noise_c8 += (e->noise_lf - e->noise_c8) * TWO_PI * 3.34f * dt;      /* C8 10u into half the joystick pot */
    float nlf = e->noise_lf - e->noise_c8;

    /* joystick: X through a pair of diodes, both axes 51k into the depth pots */
    float jx = clampf(p[DP_JOY_X] * 0.2f + e->bend, -1, 1) * 15.0f;
    float jy = clampf(p[DP_JOY_Y] * 0.2f + e->mod, -1, 1);
    /* two 1S1555 in series with X: while neither conducts R2 hangs free and Y alone
     * drives the depth pots through R1 */
    float vy = jy >= 0 ? jy * mgv : -jy * nlf, jv = 0.0893f * vy;
    float xu = jx - 0.6f, xd = (jx + 0.6f) * (jx < 0 ? 0.667f : 1.0f);           /* VR6 */
    if (xu > jv) jv = 0.0820f * (vy + xu); else if (xd < jv) jv = 0.0820f * (vy + xd);
    /* D.VIB: a key kicks C11 up to the rail; Q4 shorts the vibrato until it has leaked
     * through R20 (0.27 s) below two diode drops, 0.6 s. Trigger source [unsure] */
    /* C2 leaks through R40 (5.9 ms); IC-1 sees a new key above 0.149 V: 7.7 ms for one key,
     * 14 ms for three struck together */
    int any = e->nheld > 0, pulse = e->newkey > 0.1485f;
    e->newkey -= e->newkey * (1.0f - expf(-dt / 0.00594f));
    float vg = 1.0f;
    if (!any) e->vibd = 0.0f;
    else if (e->kbd_on == 0.0f) e->vibd = 15.6f;
    if (p[DP_VIB_DELAY] >= 0.5f) vg = clampf((1.7f - e->vibd) * (1.0f / 0.24f), 0.0f, 1.0f);
    e->vibd -= e->vibd * dt / 0.27f;
    /* master clock is linear in voltage: a fifth up at full, 100 ct = R224..R226 */
    float f = 1.0f + (p[DP_VIB_DELAY] >= 0.5f ? 0.0382f : 0.0361f) * mgv * vg * p[DP_VIB_DEPTH] * 0.1f
            + (p[DP_JOY_SG] * 0.5f / (0.0820f * 14.4f)) * jv * p[DP_FM_DEPTH] * 0.1f;
    if (--e->drift_n <= 0) { e->drift_n = (int)((2.0f + rnd(&e->rng)) / dt); e->drift_t = rnd(&e->rng); }
    e->drift += (e->drift_t - e->drift) * dt / 1.5f;
    f *= exp2f((p[DP_TUNE] + e->drift * p[DP_DRIFT] * 1.2f) / 1200.0f + (p[DP_OCTAVE] >= 0.5f ? 1.0f : 0.0f));
    e->pitch_t = maxf(f, 0.05f);
    e->pitch += (e->pitch_t - e->pitch) * (snap ? 1.0 : (double)(dt / (dt + 0.0022f)));   /* C60 */

    /* trigger bus */
    /* Single waits for R48 / C5 (5.9 ms); then C9, C8 and the two comparators */
    const int ms_s = p[DP_TRIG] >= 0.5f, ms_t = p[DP_S_TRIG] >= 0.5f;
    int gs, gt;
    if (p[DP_KEY_DELAY] >= 0.5f) {
        gs = late(&e->ds, any && !(ms_s && pulse), (int)((ms_s ? 0.0012f : 0.0070f) / dt), (int)((ms_s ? 0.0015f : 0.0074f) / dt));
        gt = late(&e->dt, any && !(ms_t && pulse), ms_t ? 1 : (int)(0.0059f / dt), ms_t ? 1 : (int)(0.0059f / dt));
    } else {
        /* Key Delay off (not on the DL-50): the envelopes start with the key. Multiple restarts
         * the attack at once, and the strings still duck for a key added to others */
        pulse = pulse && e->legato;
        gs = any; gt = any && !(ms_t && pulse);
        e->ds.out = gs; e->dt.out = gt; e->ds.t = e->dt.t = 0;
        if (ms_s && any && e->fresh) e->eg_att = 1;
    }
    e->fresh = 0;

    /* synthesizer EG: C6 2.2u, attack aims at 8.87 V and flips at 5.9 V */
    if (gs && !e->gate_was) e->eg_att = 1;
    if (!gs) e->eg_att = 0;
    e->gate_was = gs;
    float tgt, R;
    if (e->eg_att)  { tgt = 8.87f; R = 800.0f + 2e6f * taper(p[DP_ATTACK]); }
    else if (gs)    { tgt = 5.57f * p[DP_SUSTAIN] * 0.1f; R = 12.5e3f + 1e6f * taper(p[DP_DECAY]); }
    else            { tgt = 0.0f; R = 1100.0f + 2e6f * taper(p[DP_RELEASE]); }
    e->eg += (tgt - e->eg) * (1.0f - expf(-dt / (R * 2.2e-6f)));
    if (e->eg_att && e->eg >= 5.9f) { e->eg = 5.9f; e->eg_att = 0; }

    /* strings EG: C7 6.8u through diodes D3 / D4; multiple trigger shorts it by 3.3k */
    {
        /* R15 / R16 / C12: 4.28 V from the Single line, 4.76 V from the Multiple one; D1
         * stops at a diode below ground, so the release really reaches 0 V */
        e->trv = maxf(-VBE, e->trv + ((gt ? (ms_t ? 4.76f : 4.28f) : -4.56f) - e->trv) * (1.0f - expf(-dt / 0.00111f)));
        float in = e->trv, v = e->seg;
        if (in - VBE > v) v += (in - VBE - v) * (1.0f - expf(-dt / ((4.7e3f + 1e6f * taper(p[DP_S_ATTACK])) * 6.8e-6f)));
        else if (in + VBE < v) v += (in + VBE - v) * (1.0f - expf(-dt / ((4.7e3f + 1e6f * taper(p[DP_S_RELEASE])) * 6.8e-6f)));
        if (pulse && ms_t) v -= v * dt / 0.0224f;
        e->seg = v;
    }
    float c1 = vca_cv(&e->vb1, p[DP_VCA_MODE] >= 0.5f ? (gs ? 5.2f : 0.0f) : e->eg, dt, 5.0f);
    float c2 = vca_cv(&e->vb2, e->seg, dt, 4.28f - 2.0f * VBE);
    e->cv1d = (c1 - e->cv1) / CT; e->cv2d = (c2 - e->cv2) / CT;

    /* cutoff: currents into the base of Q12 (1939 ohm to ground) */
    /* C1 follows the resistor ladder through R27 (3 ms), or at once through D1 when a higher
     * key pulls it down. Q15 passes it to C4 only once C3 has let its gate rise, 7 ms or
     * more after the first key (its pinch-off, 2.5 V, is typical) [unsure] */
    float kn = any ? e->kbd_v : 8.98f, kwait = e->kbd_v < 7.2f ? 0.007f * logf(17.5f / (7.3f - e->kbd_v)) : 0.036f;
    if (p[DP_KEY_DELAY] < 0.5f) { kwait = 0.0f; if (any && e->kbd_on == 0.0f) e->kbd_c = kn; }
    e->kbd_c = snap ? e->kbd_v : e->kbd_c + (kn - e->kbd_c) * dt / (dt + 0.0030f);
    if (e->kbd_c > (kn + VBE) * 1.332f) e->kbd_c = (kn + VBE) * 1.332f;
    if (any) e->kbd_on += dt; else e->kbd_on = 0.0f;
    if (p[DP_KBD_FOLLOW] < 0.5f) e->kbd_sm = 0.0f;
    else if (snap) e->kbd_sm = e->kbd_v > 0.0f ? e->kbd_v - 4.98f : 0.0f;
    else if (e->kbd_on > kwait)
        e->kbd_sm += (e->kbd_c - 4.98f - e->kbd_sm) * dt / (dt + 0.0022f);
    float oct = (p[DP_CUTOFF] - 5.0f) * 0.2f * 15.0f * (1939.0f / 272.5e3f / OCT_V)
              - e->kbd_sm * (1939.0f / 180e3f / OCT_V)
              - p[DP_EG_DEPTH] * 0.2f * maxf(0.0f, 5.98f - VBE - e->eg) * (1939.0f / 49.5e3f / OCT_V)
              + p[DP_JOY_VCF] * jv * p[DP_FCM_DEPTH] * 0.1f * (1939.0f / 33e3f / OCT_V);
    float fc = FC_CENTRE * exp2f(clampf(oct, -9.0f, 7.0f)), r = fc / FC_LIMIT;
    fc /= sqrtf(sqrtf(1.0f + r * r * r * r));
    /* prewarped where the resonance sits (0.68 of the pole), not at the pole */
    float G = tanf(PI_F * 0.68f * fc / e->fs2) * (1.0f / 0.68f);
    if (snap) { e->G = G; e->dG = 0; } else e->dG = (G - e->G) / CT;
    float rr = p[DP_RESO] * 0.1f;
    e->K = RESO_KMAX * 39.0f * rr / (39.0f + 10.0f * rr * (1.0f - rr));
    e->kbp = (RESO_KMAX * 39.0f) / 220.0f;
    e->bpm = e->p[DP_FILTER_MODE] >= 0.5f;

    /* keyers: 13.6 ms on; 36 ms off while another key is down, else 4.8 s (R148) */
    const float ka = 1.0f - expf(-dt / 0.0137f), kr = 1.0f - expf(-dt / 0.0356f), kl = 1.0f - expf(-dt / 4.84f);
    float ns[12][NBITS], nt[12][NBITS]; int on[12] = {0};
    memset(ns, 0, sizeof ns); memset(nt, 0, sizeof nt);
    float s16 = 0, so = 0;
    if (e->nact) for (int n = 0; n < NOTES; n++) {
        if (!e->act[n]) continue;
        float v = e->env[n];
        v += e->held[n] ? (1.0f - v) * ka : -v * (any ? kr : kl);
        e->env[n] = v;
        float a16 = keyer(KEY_VEN * v, e->x16), ao = keyer(KEY_VEN * v, e->xo);
        if (!e->held[n] && KEY_VEN * v <= KEY_VT) { e->act[n] = 0; e->nact--; }
        int pc = n % 12, k = 8 - n / 12;          /* bit of the 2' square */
        on[pc] = 1;
        for (int j = 0; j < 4; j++) {
            float am = j ? ao : a16;
            ns[pc][k + 3 - j] += am * e->wsyn[j]; nt[pc][k + 3 - j] += am * e->wstr[j];
        }
        s16 += a16; so += ao;
    }
    for (int i = 0; i < 12; i++) {
        pc_t *c = &e->pc[i];
        if (!on[i] && !c->on) continue;
        c->ls = c->lt = c->gs = c->gt = 0; c->kmin = NBITS; c->kmax = 0; int live = 0;
        for (int k = 0; k < NBITS; k++) {
            /* land exactly on last tick's target, then ramp to the new one */
            c->ws[k] += c->ds[k] * CT; c->wt[k] += c->dt[k] * CT;
            c->ds[k] = (ns[i][k] - c->ws[k]) / CT; c->dt[k] = (nt[i][k] - c->wt[k]) / CT;
            if (c->ws[k] == 0 && c->wt[k] == 0 && ns[i][k] == 0 && nt[i][k] == 0) continue;
            if (fabsf(c->ws[k]) + fabsf(c->wt[k]) < 1e-9f && ns[i][k] == 0 && nt[i][k] == 0) { c->ws[k] = c->wt[k] = c->ds[k] = c->dt[k] = 0; continue; }
            live = 1; if (k < c->kmin) c->kmin = k; c->kmax = k;
            float s = (c->cnt >> k) & 1 ? 1.0f : -1.0f;
            c->ls += s * c->ws[k]; c->lt += s * c->wt[k]; c->gs += s * c->ds[k]; c->gt += s * c->dt[k];
        }
        c->on = live;
    }
    /* The squares are unipolar: their mean pulls each pitch output down through 3.3k, which
     * leaves less voltage for every keyer (a chord is softer per note), and until C62 (47u,
     * 16') and C63..C65 (10u) have settled the edge goes on to the mixers: the key thump */
    e->x16 += (KEY_DROOP * s16 - e->x16) * dt / CAL(2, KEY_T16);
    e->xo += (KEY_DROOP * so - e->xo) * dt / CAL(3, KEY_TO);
    s16 -= e->x16 * (1.0f / KEY_DROOP); so -= e->xo * (1.0f / KEY_DROOP);
    float ts = KEY_DC * (s16 * e->wsyn[0] + so * (e->wsyn[1] + e->wsyn[2] + e->wsyn[3]));
    float tt = KEY_DC * (s16 * e->wstr[0] + so * (e->wstr[1] + e->wstr[2] + e->wstr[3]));
    e->dths = (ts - e->ths) / CT; e->dtht = (tt - e->tht) / CT;

    /* synth: 0.8 Vpp per note after VR14; then sliders and x3.9 in volts at IC-3, volume */
    float v1 = 3.9f * slider(p[DP_SYNTH_VOL], 0.22f), v2 = 3.9f * slider(p[DP_STRINGS_VOL], 0.68f), v3 = slider(p[DP_VOLUME], 0.68f) * OUT_GAIN;
    if (snap) { e->vsyn = v1; e->vstr = v2; e->vout = v3; e->dvsyn = e->dvstr = e->dvout = 0; }
    else { e->dvsyn = (v1 - e->vsyn) / CT; e->dvstr = (v2 - e->vstr) / CT; e->dvout = (v3 - e->vout) / CT; }
    e->wid = p[DP_WIDTH] * 0.1f;
}

/* ---- audio ------------------------------------------------------------------ */

/* Four OTA stages (IC-10, IC-11). The resonance amplifier drives the input AND
 * the feet of C21 and C23, so its loop is a band-pass: the bass stays, and the
 * same node makes the band-pass mode. Solved without delay; each tanh enters as a
 * gain taken from the previous pass. */
#define VS1 (2.0f * VT / 0.02133f)
#define VS2 (2.0f * VT / 0.02107f)
#define GIN 0.2128f
static inline float sink(float x, float lim) {     /* what R137 takes away from an output below lim */
    if (x > lim + 0.1f) return 0.0f;
    return lim + 0.1f * expf(maxf((x - lim - 0.1f) * 10.0f, -30.0f)) - x;
}
static inline float vcf(delta_engine_t *e, float in) {
    const float G = e->G, K = e->K;
    float vl = e->bpm ? 0.0f : in, vb = e->bpm ? in * e->kbp : 0.0f;
    float x1 = e->x[0], x2 = e->x[1], x3 = e->x[2], x4 = e->x[3], u = -K * x4 - vb;
    float G1 = 0, G2 = 0, G3 = 0, G4 = 0;
    /* the 13600's output buffers cannot sink: 15k to -15 V against the load stops the last
     * stage at -1.4 V (R95 + R96, VR13, R136) and the others at -3.75 V. d = output - capacitor */
    float d1o = sink(x1, -3.75f), d2o = sink(x2, -3.75f), d3o = sink(x3, -3.75f), d4o = sink(x4, -1.405f);
    u = -K * (x4 + d4o) - vb;
    for (int it = 0; it < 2; it++) {
        G1 = G * tanhc((x1 + d1o + GIN * (vl + u)) * (1.0f / VS1));
        G2 = G * tanhc((x2 + d2o + x1 + d1o) * (1.0f / VS2));
        G3 = G * tanhc((x3 + d3o + x2 + d2o) * (1.0f / VS2));
        G4 = G * tanhc((x4 + d4o + x3 + d3o) * (1.0f / VS2));
        float d1 = 1.0f / (1.0f + G1), d2 = 1.0f / (1.0f + G2), d3 = 1.0f / (1.0f + G3), d4 = 1.0f / (1.0f + G4);
        float A1 = (e->c1 - G1 * (GIN * vl + d1o)) * d1, B1 = (1.0f - G1 * GIN) * d1;
        float A2 = (e->c2 - G2 * (A1 + d1o + d2o)) * d2,       B2 = -G2 * B1 * d2;
        float A3 = (e->c3 - G3 * (A2 + d2o + d3o)) * d3,       B3 = (1.0f - G3 * B2) * d3;
        float A4 = (e->c4 - G4 * (A3 + d3o + d4o)) * d4,       B4 = -G4 * B3 * d4;
        u = clampf((-K * (A4 + d4o) - vb) / (1.0f + K * B4), -13.0f, 13.0f);
        x1 = A1 + B1 * u; x2 = A2 + B2 * u; x3 = A3 + B3 * u; x4 = maxf(A4 + B4 * u, -13.0f);
        d1o = sink(x1, -3.75f); d2o = sink(x2, -3.75f); d3o = sink(x3, -3.75f); d4o = sink(x4, -1.405f);
    }
    e->x[0] = x1; e->x[1] = x2; e->x[2] = x3; e->x[3] = x4;
    e->c1 = 2.0f * (x1 - u) - e->c1; e->c2 = 2.0f * x2 - e->c2;
    e->c3 = 2.0f * (x3 - u) - e->c3; e->c4 = 2.0f * x4 - e->c4;
    return x4 + d4o;
}

/* MN3004 with its own clock: input sampled at each tick, output a held step */
static inline float bbd_tick(delta_engine_t *e, bbd_t *b, float inc) {
    b->ph += inc;
    if (b->ph >= 1.0f) {
        b->ph -= 1.0f;
        float f = b->ph / inc;                   /* samples since the tick */
        float t = 1.0f - f, y0 = e->in3, y1 = e->in2, y2 = e->in1;
        /* 3-point parabola through the last samples, at time -f */
        float x = y1 + 0.5f * t * ((y2 - y0) + t * (y2 - 2.0f * y1 + y0));
        x = x > 3.2f ? 3.2f : (x < -3.5f ? -3.5f : x);     /* data sheet: linear from -4.3 to -11 V, bias -7.5 */
        x -= 0.012f * x * x * x + 0.004f * x * x;   /* 0.4 % THD at 0.78 V rms */
        float o = b->buf[b->pos];
        b->buf[b->pos] = x; b->pos = (b->pos + 1) & 255;
        step_add(&b->st, o - b->held, f);
        b->held = o;
    }
    float y = lp1(&b->rc, e->gbbd, e->abbd * (step_out(&b->st, b->held) + BBD_NOISE * rnd(&e->rng)));
    y = bq(&e->q4, &b->f1, y);
    return bq(&e->q3, &b->f2, y);
}

static inline float ens_out(const delta_engine_t *e, schain_t *s, float dry, float wet) {
    float x = 0.2f * lp1(&s->dry, e->gdry, dry) + 0.22f * wet;
    x = lp1(&s->sum, e->gsum, x);
    x += lp1(&s->shelf, e->gshelf, x);
    return x - lp1(&s->hp, e->ghp, x);
}

/* clock voltage: IC-8 mixes the slow and fast rings; D5 halves the downswing */
static float bbd_clock(float phs, float phf) {
    float ss = sinf(TWO_PI * phs), sf = sinf(TWO_PI * phf);
    ss += 0.045f * (3.0f * ss - 4.0f * ss * ss * ss); sf += 0.027f * (3.0f * sf - 4.0f * sf * sf * sf);
    float i = LFO_AMP * (ss / 120.0f + sf / 680.0f), v = -i * 270.0f;
    if (v < -VBE) v = -(i + VBE / 200.0f) / (1.0f / 270.0f + 1.0f / 200.0f);
    return BBD_HZ_V * (clampf(7.5f + v, BBD_VTH + 1.0f, 13.5f) - BBD_VTH);
}

static inline float rail(float x) {            /* IC-3 on +-15 V: straight to 12 V, never past 13.5 */
    float a = fabsf(x);
    if (a <= 12.0f) return x;
    float y = 12.0f + 1.5f * ftanh((a - 12.0f) * (1.0f / 1.5f));
    return x < 0 ? -y : y;
}
static inline float softclip(float x) {        /* clean to 0.8, then to 1.0 */
    float a = fabsf(x);
    if (a <= 0.8f) return x;
    float y = 0.8f + 0.2f * ftanh((a - 0.8f) * 5.0f);
    return x < 0 ? -y : y;
}

static inline float decim(const float *h, int p) {   /* h: 32-ring, p newest */
    float y = 0.5f * h[(p - 15) & 31];
    for (int i = 0; i < 8; i++) y += HB[i] * (h[(p - 14 + 2 * i) & 31] + h[(p - 16 - 2 * i) & 31]);
    return y;
}

static int not_finite(const void *p, size_t bytes) {
    int b = 0;
    for (size_t i = 0; i < bytes; i += 4) { uint32_t u; memcpy(&u, (const char *)p + i, 4); b |= (u & 0x7f800000u) == 0x7f800000u; }
    return b;
}
void delta_render(delta_engine_t *e, float *L, float *R, int frames) {
    int n = 0, total = frames * 2;
    /* asleep: nothing gated and the tail is out */
    if (!e->nheld && e->quiet > (int)e->fs2 / 4) {
        memset(L, 0, sizeof(float) * frames); memset(R, 0, sizeof(float) * frames);
        for (int i = 0; i < total; i += CT) {
            control(e, 0);
            e->ths += e->dths * CT; e->tht += e->dtht * CT; e->G += e->dG * CT;
            e->vsyn += e->dvsyn * CT; e->vstr += e->dvstr * CT; e->vout += e->dvout * CT;
        }
        e->cv1 = e->cv2 = 0.0f;
        return;
    }
    const float ig = 1.0f / e->fs2;
    while (n < total) {
        control(e, 0);
        int m = total - n < CT ? total - n : CT;
        /* clocks */
        float phi[2];
        for (int b = 0; b < 2; b++) {
            float o = b * (1.0f / 3.0f), hz = bbd_clock(e->lfs + o, e->lff + o);
            phi[b] = clampf(hz * ig, 0.05f, 0.98f);
        }
        e->lfs += LFO_SLOW * m * ig; e->lfs -= (int)e->lfs;
        e->lff += LFO_FAST * m * ig; e->lff -= (int)e->lff;
        double inc[12];
        for (int i = 0; i < 12; i++) inc[i] = 2.0 * 8372.018 * 478.0 / TOS[i] * e->pitch * ig;
        const int wide = e->wid > 0.0f;
        /* sections whose fader is down cost nothing; silent counters free-run */
        const int do_syn = e->vsyn > 1e-7f || e->dvsyn != 0.0f;
        const int do_str = e->vstr > 1e-7f || e->dvstr != 0.0f;
        int live[12], nl = 0;
        for (int i = 0; i < 12; i++) {
            pc_t *c = &e->pc[i];
            if (c->on) { live[nl++] = i; continue; }
            c->ph += inc[i] * m; int k = (int)c->ph; c->ph -= k; c->cnt += (uint32_t)k;
        }

        for (int s = 0; s < m; s++, n++) {
            float ls = 0, lt = 0;
            for (int j = 0; j < nl; j++) {
                const int i = live[j];
                pc_t *c = &e->pc[i];
                c->ph += inc[i];
                c->ls += c->gs; c->lt += c->gt;
                while (c->ph >= 1.0) {
                    c->ph -= 1.0;
                    uint32_t old = c->cnt++, chg = old ^ c->cnt;
                    if (!(chg >> c->kmin)) continue;
                    float hs = 0, ht = 0, qs = 0, qt = 0;
                    for (int k = c->kmin; k <= c->kmax && ((chg >> k) & 1); k++) {
                        float d = (c->cnt >> k) & 1 ? 2.0f : -2.0f;
                        hs += d * (c->ws[k] + c->ds[k] * s); ht += d * (c->wt[k] + c->dt[k] * s);
                        qs += d * c->ds[k]; qt += d * c->dt[k];
                    }
                    float f = (float)(c->ph / inc[i]);
                    step_add(&e->os, hs, f); step_add(&e->ot, ht, f);
                    c->ls += hs; c->lt += ht; c->gs += qs; c->gt += qt;
                }
                ls += c->ls; lt += c->lt;
            }
            e->ths += e->dths; e->tht += e->dtht;
            float syn = step_out(&e->os, ls) + e->ths + e->wnoise * rnd(&e->rng);
            float str = step_out(&e->ot, lt) + e->tht + 1e-6f * rnd(&e->rng);

            /* synthesizer: VCF, then the transistor-pair VCA (a tanh, see docs) */
            e->G += e->dG; e->cv1 += e->cv1d; e->cv2 += e->cv2d;
            e->vsyn += e->dvsyn; e->vstr += e->dvstr; e->vout += e->dvout;
            float y = 0.0f, l, r;
            if (do_syn) {
                float x = vcf(e, syn);
                x += VCA_ASYM * x * x / (1.0f + fabsf(x));     /* stays monotonic */
                y = (2.54f * ftanh(x * (1.0f / 2.54f)) * 5.0f + VCA_FEED) * e->cv1;
                y = (y - lp1(&e->o1, e->go1, y)) * e->vsyn;
            }

            /* strings: ensemble, VCA, EQ */
            l = r = y;
            if (do_str) {
                float w = bq(&e->q2, &e->p2, bq(&e->q1, &e->p1, str * 0.5652f));
                e->in3 = e->in2; e->in2 = e->in1; e->in1 = w;
                float A = bbd_tick(e, &e->bb[0], phi[0]), B = bbd_tick(e, &e->bb[1], phi[1]);
                float z = ens_out(e, &e->cm, str, A + B);
                float g = tanhc(z * (1.0f / 1.86f)) * STR_GAIN * e->cv2;
                float q = z * g + 0.41f * VCA_FEED * e->cv2;
                q = -eq_tick(e, &e->cm, q - lp1(&e->cm.c1, e->gc1, q)) * e->vstr;
                l += q; r += q;
                if (wide) {
                    float sd = -eq_tick(e, &e->cs, ens_out(e, &e->cs, 0.0f, A - B) * g) * e->vstr * e->wid;
                    l += sd; r -= sd;
                }
            }
            { float d = lp1(&e->o2, e->go2, l); l = rail(l - d); r = rail(r - d);
              d = lp1(&e->o3, e->go2, l); l = (l - d) * e->vout; r = (r - d) * e->vout; }
            e->hp = (e->hp + 1) & 31; e->hL[e->hp] = l; e->hR[e->hp] = r;
            if (n & 1) { L[n >> 1] = softclip(decim(e->hL, e->hp)); R[n >> 1] = softclip(decim(e->hR, e->hp)); }
        }
    }
    /* sleep / fault watch (bit test: survives -ffast-math). The states are looked at too:
     * the clippers turn a NaN into a level, so the output alone does not show it */
    float pk = 0; int bad = 0;
#define WATCH(f) bad |= not_finite(&e->f, sizeof e->f)
    WATCH(sm); WATCH(x16); WATCH(xo); WATCH(ths); WATCH(tht); WATCH(env); WATCH(newkey); WATCH(trv); WATCH(kbd_c); WATCH(kbd_sm); WATCH(kbd_on);
    WATCH(mg); WATCH(noise_lf); WATCH(noise_c8); WATCH(nz); WATCH(vibd); WATCH(drift); WATCH(drift_t);
    WATCH(eg); WATCH(seg); WATCH(vb1); WATCH(vb2); WATCH(cv1); WATCH(cv2);
    WATCH(c1); WATCH(c2); WATCH(c3); WATCH(c4); WATCH(G); WATCH(x); WATCH(p1); WATCH(p2); WATCH(in1); WATCH(os); WATCH(ot);
    WATCH(cm); WATCH(cs); WATCH(bb[0].f1); WATCH(bb[0].f2); WATCH(bb[1].f1); WATCH(bb[1].f2); WATCH(vsyn); WATCH(vstr); WATCH(vout); WATCH(o1); WATCH(o2); WATCH(o3);
#undef WATCH
    for (int i = 0; i < frames; i++) {
        union { float f; uint32_t u; } c; c.f = L[i] + R[i];
        if ((c.u & 0x7f800000u) == 0x7f800000u) bad = 1;
        pk = maxf(pk, fabsf(L[i]) + fabsf(R[i]));
    }
    if (bad) { memset(L, 0, sizeof(float) * frames); memset(R, 0, sizeof(float) * frames); delta_reset(e); return; }
    if (!e->nheld && pk < 1e-5f) e->quiet += total; else e->quiet = 0;
}
