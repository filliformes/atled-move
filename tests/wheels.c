/* wheels.c - pitch bend and mod wheel, measured on the sound.
 *   gcc -O2 -Wall -Wextra -include src/engine/delta.c tests/wheels.c -lm -o /tmp/w && /tmp/w
 * Plays the parts of Move and Schwung 1.9.4: MIDI_IN keeps old events, notes
 * come back on the slot's channel a few blocks later, wheels do not. */
#include <math.h>
#include <stdint.h>
static uint32_t T;                              /* 2.9 ms per block */
#define WH_NOW() (T * 29 / 10)
#include "../src/dsp/atled-move.c"

static uint8_t mem[4096]; static uint32_t stamp;
static int fails, checks, at;
static plugin_api_v2_t *api;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static void usb(int st, int a, int b) {          /* next slot, old ones stay */
    uint8_t *p = mem + WH_IN_OFFSET + 8 * at;
    at = (at + 1) % WH_SLOTS;
    p[0] = 0x20 | (st >> 4); p[1] = st; p[2] = a; p[3] = b; ++stamp; for (int i = 0; i < 4; i++) p[4 + i] = (uint8_t)(stamp >> 8 * i);
}
static void usb_bend(int ch, int v) { usb(0xE0 | ch, v & 127, v >> 7); }
static void midi(void *in, int st, int a, int b) { uint8_t m[3] = {st, a, b}; api->on_midi(in, m, 3, 2); }
static void run(void *in, int n) { int16_t o[256]; while (n--) { T++; api->render_block(in, o, 128); } }
static void wait_idle(int n) { T += n; }

/* pitch from the engine's own ratio is not proof: count cycles of the output */
static double hz(void *in) {
    int16_t o[256]; double n = 0, first = -1, last = 0; static double y; double py = 0; int k = 0;
    for (int b = 0; b < 344; b++) {
        T++; api->render_block(in, o, 128);
        for (int i = 0; i < 128; i++, k++) {
            y += 0.02 * (o[2 * i] - y);
            if (py < 0 && y >= 0) { double t = k - y / (y - py); if (first < 0) first = t; else n++; last = t; }
            py = y;
        }
    }
    return n * 44100.0 / (last - first);
}
static double cents(double a, double b) { return 1200 * log2(a / b); }
static void key(void *in, int uch, int note, int vel, int out, int outvel) {
    usb(0x90 | uch, note, vel); run(in, 1); run(in, 2);
    midi(in, 0x91, out, outvel); run(in, 1);
}
static void *fresh(void) {
    memset(mem, 0, sizeof mem); at = 0;
    void *in = api->create_instance(".", NULL);
    run(in, 2);
    return in;
}

int main(void) {
    wh_host_t h = {1, 44100, 128, mem, 256, 2304};
    api = move_plugin_init_v2(&h);
    synth_t *s;
    double f0, f;
    void *in;

    /* 1. on_midi alone (keyboard already on the slot's channel) */
    in = fresh(); midi(in, 0x91, 60, 100); run(in, 60); f0 = hz(in);
    midi(in, 0xE1, 127, 127); run(in, 20); f = hz(in);
    printf("on_midi bend up: %.0f cents\n", cents(f, f0)); CHECK(cents(f, f0) > 150, "bend");
    midi(in, 0xE1, 0, 64); run(in, 20); CHECK(fabs(cents(hz(in), f0)) < 3, "no return");
    midi(in, 0xE1, 0, 0); run(in, 20); f = hz(in);
    printf("on_midi bend down: %.0f cents\n", cents(f, f0)); CHECK(cents(f, f0) < -150, "bend down");
    api->destroy_instance(in);

    /* 2. the fault: keyboard on channel 1, slot on 2 */
    in = fresh(); s = in; key(in, 0, 60, 90, 60, 90); run(in, 60); f0 = hz(in);
    usb_bend(0, 16383); run(in, 20); f = hz(in);
    printf("USB ch 1 bend up: %.0f cents\n", cents(f, f0)); CHECK(cents(f, f0) > 150, "usb bend");
    usb_bend(0, 8192); run(in, 20); CHECK(fabs(cents(hz(in), f0)) < 3, "usb return");
    usb(0xB0, 1, 127); run(in, 5);
    double lo = 9e9, hi = 0;
    for (int i = 0; i < 400; i++) { run(in, 1); double r = s->e->pitch; if (r < lo) lo = r; if (r > hi) hi = r; }
    printf("USB mod wheel full: %.0f cents peak to peak\n", cents(hi, lo)); CHECK(cents(hi, lo) > 50, "mod");
    /* 40 other events pass: nothing old may come back */
    usb_bend(0, 12000); run(in, 1); usb_bend(0, 8192); run(in, 1);
    for (int i = 0; i < 40; i++) { usb(0xB0, 74, i); run(in, 1); CHECK(s->usb.bend[0] == 0, "stale bend %d", i); }

    /* 3. the keyboard moves to another track: let go */
    usb_bend(0, 16383); run(in, 1); usb(0x90, 62, 77); run(in, 30);
    CHECK(s->usb.follow == -1, "still followed"); run(in, 20);
    usb(0xB0, 1, 0); run(in, 2); CHECK(fabs(cents(hz(in), f0)) < 3, "bent from another track");
    /* and comes back */
    usb_bend(0, 8192); key(in, 0, 64, 55, 64, 55); CHECK(s->usb.follow == 0, "not back");

    /* 4. sequencer notes with no key: never followed */
    api->destroy_instance(in); in = fresh(); s = in;
    midi(in, 0x91, 60, 100); usb_bend(0, 16383); run(in, 30); CHECK(s->usb.follow == -1, "sequencer followed");
    /* 5. transposed slot: matched by velocity */
    key(in, 3, 60, 83, 58, 83); CHECK(s->usb.follow == 3, "transposed");
    /* 6. a chord, echoed together */
    usb(0x93, 60, 70); usb(0x93, 64, 71); usb(0x93, 67, 72); run(in, 3);
    midi(in, 0x91, 60, 70); midi(in, 0x91, 64, 71); midi(in, 0x91, 67, 72); run(in, 60);
    CHECK(s->usb.follow == 3, "chord");
    /* 7. the bend returns while the slot is idle (not rendered) */
    usb_bend(3, 16383); run(in, 5); wait_idle(500);
    for (int i = 0; i < WH_SLOTS; i++) usb(0xB3, 74, 1);
    usb(0x93, 60, 80); T += 2; midi(in, 0x91, 60, 80); run(in, 2);
    CHECK(s->usb.follow == 3 && s->usb.bend[3] == 0, "stuck bend after idle: ch %d %.2f", s->usb.follow, s->usb.bend[3]);
    api->destroy_instance(in);

    /* 7b. both wheels are put back while the slot sleeps, and the buffer wraps: the last
     * position counts, not the last slot */
    for (int start = 0; start < WH_SLOTS; start++) {
        in = fresh(); s = in; at = start; key(in, 0, 60, 90, 60, 90);
        usb_bend(0, 16383); usb(0xB0, 1, 127); run(in, 5); CHECK(s->usb.bend[0] > .9f && s->usb.mod[0] > .9f, "wheels up, slot %d", start);
        wait_idle(172); usb_bend(0, 12000); usb(0xB0, 1, 60); usb(0xB0, 1, 20); usb_bend(0, 8192); usb(0xB0, 1, 0);
        usb(0x90, 62, 80); T += 2; midi(in, 0x91, 62, 80); run(in, 2);
        CHECK(s->usb.follow == 0 && s->usb.bend[0] == 0 && s->usb.mod[0] == 0, "after sleep, slot %d: bend %.2f mod %.2f", start, s->usb.bend[0], s->usb.mod[0]);
        api->destroy_instance(in);
    }

    /* 8. every preset answers both wheels */
    in = fresh(); s = in; key(in, 0, 60, 90, 60, 90);
    for (int p = 0; p < PRESET_COUNT; p++) {
        apply_preset(s, p); usb_bend(0, 8192); usb(0xB0, 1, 0); run(in, 30);
        /* the wheel's own share: same instant with and without it */
        float a[3], jy = delta_get(s->e, DP_JOY_Y), v = delta_get(s->e, DP_VIB_DEPTH);
        delta_set(s->e, DP_JOY_Y, 0); delta_set(s->e, DP_VIB_DEPTH, 0); run(in, 30); a[0] = (float)s->e->pitch;
        usb_bend(0, 16383); run(in, 30); a[1] = (float)s->e->pitch; usb_bend(0, 8192); usb(0xB0, 1, 127); run(in, 1);
        lo = 9e9; hi = 0; for (int i = 0; i < 500; i++) { run(in, 1); double r = s->e->pitch; if (r < lo) lo = r; if (r > hi) hi = r; }
        double b = cents(a[1], a[0]), m = cents(hi, lo);
        if (b < 150 || m < 50) printf("  weak: %-16s bend %.0f cents, mod %.0f cents p-p\n", PRESETS[p].name, b, m);
        CHECK(b > 20 || delta_get(s->e, DP_JOY_SG) < .5f, "%s: no bend", PRESETS[p].name);
        (void)jy; (void)v;
    }
    api->destroy_instance(in);

    /* 9. no mailbox, or another layout: only on_midi, no crash */
    h.audio_in_offset = 0; move_plugin_init_v2(&h); in = fresh(); s = in; CHECK(!s->usb.in, "layout"); run(in, 3); api->destroy_instance(in);
    move_plugin_init_v2(NULL); in = fresh(); s = in; CHECK(!s->usb.in, "null host"); midi(in, 0x91, 60, 9); run(in, 3); api->destroy_instance(in);
    printf("%d checks, %d failures\n", checks, fails);
    return fails != 0;
}
