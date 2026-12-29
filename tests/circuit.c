/* circuit.c - the parts found by the full read of the manual, each measured on the engine.
 *   gcc -O2 -Wall -Wextra tests/circuit.c -lm -o /tmp/c && /tmp/c */
#include "../src/engine/delta.c"
#include <stdio.h>
static int fails, checks;
#define OK(c, ...) do { checks++; int ok_ = (c); fails += !ok_; printf(ok_ ? "  ok   " : "  FAIL "); printf(__VA_ARGS__); puts(""); } while (0)
static float L[128], R[128];
static delta_engine_t *mk(void) {
    delta_engine_t *e = delta_create(44100); delta_set(e, DP_KBD_FOLLOW, 0); delta_set(e, DP_CUTOFF, 10);
    delta_set(e, DP_RESO, 0); delta_set(e, DP_STRINGS_VOL, 0); delta_set(e, DP_KEY_DELAY, 1); delta_snap(e); return e;
}
static double run(delta_engine_t *e, double s) {              /* rms over s seconds */
    double a = 0; int n = (int)(s * 44100 / 128), k = 0;
    for (int b = 0; b < n; b++) { delta_render(e, L, R, 128); for (int i = 0; i < 128; i++, k++) a += L[i] * L[i]; }
    return sqrt(a / (k ? k : 1));
}
#define DB(x) (20 * log10((x) + 1e-12))

int main(void) {
    delta_engine_t *e;
    /* S10430 against its data sheet */
    double k15 = keyer(15, 0) / keyer(25, 0), k3 = 500 * keyer(3, 0) / keyer(25, 0), k1 = keyer(1, 0);
    OK(k15 >= .5 && k15 <= .75 && k3 >= .5 && k1 == 0, "S10430: %.0f %% at -15 V (50-75), %.1f uA at -3 V (>= 0.5), %g at -1 V", k15 * 100, k3, k1);
    /* droop: five more keys, a tone none of them shares; the state is the pitch output itself */
    e = mk(); delta_note_on(e, 48); run(e, 1); double x1 = e->xo, a1 = keyer(KEY_VEN, e->xo);
    for (int i = 0; i < 5; i++) delta_note_on(e, 50 + 2 * i);
    run(e, 1); double a6 = keyer(KEY_VEN, e->xo);
    OK(DB(a6 / a1) < -1.8 && DB(a6 / a1) > -2.8, "R228..R231: %.2f V for one key, %.2f V for six, each key %.1f dB softer", x1, e->xo, -DB(a6 / a1));
    delta_destroy(e);
    /* modulation generator */
    for (int s = 0; s < 2; s++) {
        e = mk(); delta_set(e, DP_MG_SPEED, s ? 7 : .1f); delta_snap(e); run(e, 2); int up = 0, n = 0, turns = 0, last = e->mgdir; double T = 20;
        for (int b = 0; b < (int)(T * 44100 / 8); b++) { delta_render(e, L, R, 8); up += e->mgdir > 0; n++; turns += e->mgdir != last; last = e->mgdir; }
        double sh = (double)up / n, per = 2 * T / turns;
        if (!s) OK(fabs(sh - .42) < .02 && fabs(per - 1.152) < .05, "MG at its slowest: rises %.0f %% of the cycle, period %.3f s (real unit 42 %%, 1.152 s)", sh * 100, per);
        else OK(fabs(sh - .5) < .02, "MG at 7: rises %.0f %%", sh * 100);
        delta_destroy(e);
    }
    /* C8: joystick noise without its slow part */
    e = mk(); double sl = 0, al = 0, lp = 0; for (int b = 0; b < 200000; b++) { delta_render(e, L, R, 8); float v = e->noise_lf - e->noise_c8; lp += (v - lp) * 6.2832 * .5 * 8 / 44100; sl += lp * lp; al += v * v; }
    OK(sqrt(sl / al) < .2, "C8: %.0f %% of the joystick noise left below 0.5 Hz", 100 * sqrt(sl / al)); delta_destroy(e);
    /* strings: Single against Multiple, and a release that ends */
    double lv[2];
    for (int m = 0; m < 2; m++) { e = mk(); delta_set(e, DP_SYNTH_VOL, 0); delta_set(e, DP_STRINGS_VOL, 8); delta_set(e, DP_S_ATTACK, 0); delta_set(e, DP_S_RELEASE, 5); delta_set(e, DP_S_TRIG, m); delta_snap(e);
        delta_note_on(e, 60); run(e, 2); lv[m] = run(e, 8);
        if (!m) { delta_note_off(e, 60); int i = 0; while (i < 3000 && e->cv2 > 0) { delta_render(e, L, R, 128); i++; }
            OK(i < 3000, "D1: strings release 5 is over after %.2f s", i * 128 / 44100.); }
        delta_destroy(e); }
    OK(DB(lv[1] / lv[0]) > .7 && DB(lv[1] / lv[0]) < 1.9, "R15 / R16: Multiple is %.1f dB louder than Single", DB(lv[1] / lv[0]));
    /* trigger delays */
    for (int m = 0; m < 2; m++) { e = mk(); delta_set(e, DP_TRIG, m); delta_snap(e); run(e, .1); delta_note_on(e, 60); int i = 0; while (!e->eg_att && i < 4000) { delta_render(e, L, R, 8); i++; }
        double ms = i * 8 / 44.1; OK(ms > 6 && ms < 10, "%s: the envelope starts %.1f ms after the key", m ? "Multiple" : "Single", ms); delta_destroy(e); }
    /* Key Delay off: nothing waits, a legato key in Multiple still restarts the attack, the cutoff is right at once */
    for (int m = 0; m < 2; m++) { e = mk(); delta_set(e, DP_KEY_DELAY, 0); delta_set(e, DP_TRIG, m); delta_set(e, DP_S_TRIG, m); delta_set(e, DP_DECAY, 0); delta_set(e, DP_SUSTAIN, 3); delta_set(e, DP_KBD_FOLLOW, 1); delta_snap(e);
        run(e, .1); delta_note_on(e, 40); delta_render(e, L, R, 8); int a0 = e->eg_att, t0 = e->trv > -VBE; run(e, .5); int idle = e->eg_att; float seg = e->seg;
        delta_note_on(e, 83); delta_render(e, L, R, 8); int a1 = e->eg_att; run(e, .02); float k1 = e->kbd_sm; int duck = e->seg < seg * .9f;
        OK(a0 && t0 && !idle && a1 == m && duck == m && fabsf(k1 + 3.98f) < .05f, "Key Delay off, %s: envelopes start with the key, a legato key %s", m ? "Multiple" : "Single", m ? "restarts them" : "does not"); delta_destroy(e); }
    /* D.VIB */
    for (int m = 0; m < 2; m++) { e = mk(); delta_set(e, DP_VIB_DEPTH, 10); delta_set(e, DP_MG_SPEED, 8); delta_set(e, DP_VIB_DELAY, m); delta_snap(e); run(e, .3); delta_note_on(e, 60);
        double w[3]; for (int k = 0; k < 3; k++) { double lo = 9, hi = 0; for (int b = 0; b < 1378; b++) { delta_render(e, L, R, 8); if (b > 100) { if (e->pitch < lo) lo = e->pitch; if (e->pitch > hi) hi = e->pitch; } } w[k] = 1200 * log2(hi / lo); }
        OK(m ? w[0] < 1 && w[1] < 1 && w[2] > 100 : w[0] > 100, "Vib Delay %s: %.0f, %.0f, %.0f cents in the first three quarter seconds", m ? "On " : "Off", w[0], w[1], w[2]); delta_destroy(e); }
    /* keyboard follower: a detached key opens on the old cutoff, a legato one does not */
    e = mk(); delta_set(e, DP_KBD_FOLLOW, 1); delta_snap(e); delta_note_on(e, 40); run(e, .3); delta_note_off(e, 40); run(e, .3); float old = e->kbd_sm; delta_note_on(e, 83); run(e, .004); float a = e->kbd_sm; run(e, .1);
    OK(a == old && fabsf(e->kbd_sm - old) > 5, "Q15: held at %.1f V for the first 4 ms, then %.1f V", old, e->kbd_sm); delta_destroy(e);
    /* C2: the pulse of a chord */
    for (int n = 1; n <= 3; n += 2) { e = mk(); run(e, .1); for (int i = 0; i < n; i++) delta_note_on(e, 60 + i); int i = 0; while (e->newkey > .1485f) { delta_render(e, L, R, 8); i++; }
        double ms = i * 8 / 44.1; OK(fabs(ms - (n == 1 ? 7.7 : 14.2)) < .5, "C2: %d key%s struck together, %.1f ms pulse", n, n > 1 ? "s" : "", ms); delta_destroy(e); }
    /* VCA: opens late, closes with a fade */
    e = mk(); delta_set(e, DP_VCA_MODE, 1); delta_snap(e); delta_note_on(e, 60); run(e, .5); float g0 = e->cv1; delta_note_off(e, 60);
    while (e->ds.out) delta_render(e, L, R, 8);
    { int i = 0; while (e->cv1 > g0 * .01f) { delta_render(e, L, R, 8); i++; } double ms = i * 8 / 44.1;
      OK(fabsf(g0 - .93f) < .06f && ms > 2 && ms < 8, "C25: Gate gain %.2f, -40 dB %.1f ms after the gate", g0, ms); } delta_destroy(e);
    /* R137 */
    OK(sink(0, -1.405f) == 0 && fabsf(-6 + sink(-6, -1.405f) + 1.405f) < .01f, "R137: the filter's output stops at %.2f V", -6 + sink(-6, -1.405f));
    /* loaded sliders */
    OK(fabs(DB(slider(10, .68f)) + .66) < .15 && fabs(DB(slider(5, .22f) / .5) + .6) < .15, "VR7, VR8: %.1f dB at 10 for the strings, %.1f dB at 5 for the synthesizer", DB(slider(10, .68f)), DB(slider(5, .22f) / .5));
    /* IC-3 */
    OK(rail(11) == 11 && rail(100) <= 13.5f && rail(-100) >= -13.5f, "IC-3: clean to 12 V, never past %.1f V", rail(100));
    /* C11 / C24 */
    /* MN3004 output, R13-R16, C11, R19, R20, C13, C14: the digital sections against the network's nodes */
    e = delta_create(44100); double worst = 0, h8 = 0;
    for (double f = 100; f < 14000; f *= 1.1) {
        double x = 15.9e3, RL = 33.8e3, r = 12e3, w = 2 * M_PI * f, a = 2 * M_PI * f / e->fs2;
        /* from the follower back: P = 1, N, S, as complex numbers */
        double nr = 1 - w * w * r * r * 1.2e-9 * 680e-12, ni = 2 * w * r * 680e-12, cr = -w * w * r * 680e-12 * r * 1.2e-9, ci = w * r * 680e-12;
        double sr = nr * (1 + x / RL) - ni * w * x * 2.2e-9 + x / r * cr, si = ni * (1 + x / RL) + nr * w * x * 2.2e-9 + x / r * ci;
        double ref = -10 * log10(sr * sr + si * si);
        /* one pole then biquad, driven by a sine */
        float z = 0; bqs_t q = {0, 0}; double c = 0, s = 0; int n = 60000;
        for (int i = 0; i < n; i++) { float y = bq(&e->q4, &q, lp1(&z, e->gbbd, e->abbd * (float)sin(a * i))); if (i >= n / 2) { c += y * cos(a * i); s += y * sin(a * i); } }
        double got = 20 * log10(sqrt(c * c + s * s) * 4 / n); if (fabs(got - ref) > worst) worst = fabs(got - ref); if (f < 8000) h8 = ref;
    }
    OK(worst < .5 && fabs(DB(e->abbd) + 3.35) < .1, "MN3004 output network: %.1f dB, %.1f dB at 8 kHz, model within %.2f dB up to 14 kHz", DB(e->abbd), h8, worst); delta_destroy(e);
    printf("%d checks, %d failures\n", checks, fails); return fails != 0;
}
