/* atled-move.c - Schwung adapter for Atled, a circuit model of the Korg Delta
 * DL-50.  Author: Filliformes   License: MIT
 *
 * Thin layer only: MIDI, parameters, presets, state and int16 output.  All the
 * sound is in ../engine/delta.c.
 *
 * API: plugin_api_v2_t  |  Audio: 44100 Hz, 128 frames/block, stereo int16 out.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../engine/delta.h"
#include "presets.h"
#include "ui_tables.h"      /* generated: keys, CHAIN_PARAMS, UI_HIERARCHY */
#include "usb_wheels.h"

_Static_assert(PRESET_COUNT == UI_PRESET_COUNT, "presets.h changed: run scripts/gen_ui.py");

#define SAMPLE_RATE  44100.0f
#define BLOCK        128

typedef struct {
    delta_engine_t *e;
    int      preset;
    int      wheel;              /* 0 = MG, 1 = Noise */
    float    bend, mod;          /* last pitch bend -1..1 and CC1 0..1, by on_midi */
    usb_wheels_t usb;            /* the same, straight from the keyboard */
    int      hold;               /* CC64 */
    uint8_t  key_down[128];      /* physically held */
    uint8_t  sounding[128];      /* note_on sent, note_off not yet */
    uint32_t rng;
} synth_t;

/* ── parameters ─────────────────────────────────────────────────────────── */

static int is_global(int p) {
    return p == DP_VOLUME || p == DP_TUNE || p == DP_WIDTH || p == DP_DRIFT || p == DP_KEY_DELAY;
}

static float dp_default(int p) {
    float lo, hi, def;
    delta_range(p, &lo, &hi, &def);
    return def;
}

static void apply_preset(synth_t *s, int idx) {
    if (idx < 0 || idx >= PRESET_COUNT) return;
    float v[DP_COUNT];
    for (int p = 0; p < DP_COUNT; p++) v[p] = dp_default(p);
    for (const dp_set_t *o = PRESETS[idx].set; o->param >= 0; o++)
        if (o->param < DP_COUNT) v[o->param] = o->value;
    for (int p = 0; p < DP_COUNT; p++)
        if (!is_global(p)) delta_set(s->e, p, v[p]);
    delta_snap(s->e);
    s->preset = idx;
}

static void send_wheels(synth_t *s) {
    int ch = s->usb.follow;
    float bend = ch < 0 ? s->bend : s->usb.bend[ch], mod = ch < 0 ? s->mod : s->usb.mod[ch];
    delta_bend(s->e, bend);
    delta_mod(s->e, s->wheel ? -mod : mod);
}

/* Globals, then the Init preset (preset 0): a new instance and the Init trigger
 * give the same sound. */
static void set_defaults(synth_t *s) {
    for (int p = 0; p < DP_COUNT; p++)
        if (is_global(p)) delta_set(s->e, p, dp_default(p));
    s->wheel = 0;
    send_wheels(s);
    apply_preset(s, 0);
}

/* ── randomize ──────────────────────────────────────────────────────────── */

static float rnd01(synth_t *s) {
    uint32_t x = s->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s->rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f);
}

static int chance(synth_t *s, float p) { return rnd01(s) < p; }

/* lo..hi in 0.1 panel steps */
static float rnd_knob(synth_t *s, float lo, float hi) {
    int steps = (int)((hi - lo) * 10.0f + 0.5f);
    return lo + 0.1f * (float)(int)(rnd01(s) * (float)(steps + 1));
}

/* A musical patch within the panel.  Globals, octave and the depths stay; a stick
 * parked by a preset goes back to the centre.
 * One footage is always well up, and at least one of the two volumes too. */
static void rnd_patch(synth_t *s) {
    delta_engine_t *e = s->e;
    static const int FEET[4] = {DP_SG16, DP_SG8, DP_SG4, DP_SG2};
    delta_set(e, DP_JOY_X, 0.0f);
    delta_set(e, DP_JOY_Y, 0.0f);
    int lead = (int)(rnd01(s) * 4.0f) & 3;
    for (int i = 0; i < 4; i++) {
        float v = 0.0f;
        if (i == lead)             v = rnd_knob(s, 6.0f, 10.0f);
        else if (chance(s, 0.35f)) v = rnd_knob(s, 2.0f, 8.0f);
        delta_set(e, FEET[i], v);
    }
    delta_set(e, DP_NOISE, chance(s, 0.15f) ? rnd_knob(s, 0.5f, 4.0f) : 0.0f);

    float depth = rnd_knob(s, -2.0f, 4.0f);
    delta_set(e, DP_EG_DEPTH, depth);
    delta_set(e, DP_CUTOFF, depth < 0.0f ? rnd_knob(s, 5.5f, 9.0f) : rnd_knob(s, 3.0f, 8.0f));
    delta_set(e, DP_RESO, rnd_knob(s, 0.0f, 6.5f));
    delta_set(e, DP_FILTER_MODE, chance(s, 0.2f));
    delta_set(e, DP_KBD_FOLLOW, chance(s, 0.75f));

    delta_set(e, DP_ATTACK, chance(s, 0.7f) ? rnd_knob(s, 0.0f, 2.0f) : rnd_knob(s, 2.0f, 6.0f));
    delta_set(e, DP_DECAY, rnd_knob(s, 2.0f, 8.0f));
    delta_set(e, DP_SUSTAIN, rnd_knob(s, 3.0f, 10.0f));
    delta_set(e, DP_RELEASE, rnd_knob(s, 0.5f, 6.0f));
    delta_set(e, DP_VCA_MODE, chance(s, 0.15f));
    delta_set(e, DP_TRIG, chance(s, 0.4f));

    delta_set(e, DP_OCT_BAL, rnd_knob(s, 1.0f, 9.0f));
    delta_set(e, DP_S_ATTACK, rnd_knob(s, 0.0f, 6.0f));
    delta_set(e, DP_S_RELEASE, rnd_knob(s, 2.0f, 8.0f));
    delta_set(e, DP_S_TRIG, chance(s, 0.3f));
    delta_set(e, DP_EQ_LOW, rnd_knob(s, -2.0f, 3.0f));
    delta_set(e, DP_EQ_HIGH, rnd_knob(s, -2.0f, 3.0f));

    delta_set(e, DP_VIB_DEPTH, chance(s, 0.25f) ? rnd_knob(s, 0.5f, 3.0f) : 0.0f);
    delta_set(e, DP_MG_SPEED, rnd_knob(s, 2.0f, 7.0f));

    /* one section leads (7..10); the other is off or clearly audible */
    float a = rnd_knob(s, 7.0f, 10.0f);
    float b = chance(s, 0.25f) ? 0.0f : rnd_knob(s, 5.0f, 9.0f);
    int synth_leads = chance(s, 0.5f);
    delta_set(e, DP_SYNTH_VOL, synth_leads ? a : b);
    delta_set(e, DP_STRINGS_VOL, synth_leads ? b : a);
    delta_snap(e);
}

/* ── lifecycle ──────────────────────────────────────────────────────────── */

static void *create_instance(const char *module_dir, const char *json_defaults) {
    (void)module_dir; (void)json_defaults;
    synth_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->e = delta_create(SAMPLE_RATE);
    if (!s->e) { free(s); return NULL; }
    wh_init(&s->usb);
    s->rng = (0x9e3779b9u ^ (uint32_t)(uintptr_t)s) | 1u;
    set_defaults(s);
    return s;
}

static void destroy_instance(void *instance) {
    synth_t *s = instance;
    if (!s) return;
    delta_destroy(s->e);
    free(s);
}

/* ── MIDI ───────────────────────────────────────────────────────────────── */

static void key_on(synth_t *s, int note) {
    /* re-struck while only the pedal holds it: a new key press */
    if (s->sounding[note] && !s->key_down[note]) delta_note_off(s->e, note);
    s->key_down[note] = 1;
    s->sounding[note] = 1;
    delta_note_on(s->e, note);
}

static void key_off(synth_t *s, int note) {
    s->key_down[note] = 0;
    if (s->hold || !s->sounding[note]) return;
    s->sounding[note] = 0;
    delta_note_off(s->e, note);
}

static void pedal(synth_t *s, int down) {
    s->hold = down;
    if (down) return;
    for (int n = 0; n < 128; n++)
        if (s->sounding[n] && !s->key_down[n]) {
            s->sounding[n] = 0;
            delta_note_off(s->e, n);
        }
}

static void all_off(synth_t *s) {
    memset(s->key_down, 0, sizeof s->key_down);
    memset(s->sounding, 0, sizeof s->sounding);
    s->hold = 0;
    delta_all_off(s->e);
}

static void on_midi(void *instance, const uint8_t *msg, int len, int source) {
    (void)source;
    synth_t *s = instance;
    if (!s || !msg || len < 2) return;
    uint8_t st = msg[0] & 0xF0, d1 = msg[1] & 0x7F, d2 = (len > 2) ? (msg[2] & 0x7F) : 0;

    if (st == 0x90 && d2 > 0) {
        wh_note(&s->usb, d1, d2);
        send_wheels(s);
        key_on(s, d1);
    }
    else if (st == 0x80 || (st == 0x90 && d2 == 0))  key_off(s, d1);
    else if (st == 0xE0 && len > 2) {
        s->bend = (float)(((d2 << 7) | d1) - 8192) / 8192.0f;
        send_wheels(s);
    }
    else if (st == 0xB0 && d1 == 1) {
        s->mod = (float)d2 / 127.0f;
        send_wheels(s);
    }
    else if (st == 0xB0 && d1 == 64)                 pedal(s, d2 >= 64);
    else if (st == 0xB0 && (d1 == 120 || d1 == 123)) all_off(s);
    /* 0xA0 / 0xD0 aftertouch: the DL-50 has none */
}

/* ── render ─────────────────────────────────────────────────────────────── */

static inline int16_t to_i16(float x) {
    x = x > -1.0f ? (x < 1.0f ? x : 1.0f) : -1.0f;
    return (int16_t)(x * 32767.0f);
}

static void render_block(void *instance, int16_t *out_lr, int frames) {
    synth_t *s = instance;
    float l[BLOCK], r[BLOCK];
    if (!out_lr || frames <= 0) return;
    if (!s) { memset(out_lr, 0, (size_t)frames * 2 * sizeof *out_lr); return; }
    wh_scan(&s->usb);
    send_wheels(s);
    while (frames > 0) {
        int n = frames < BLOCK ? frames : BLOCK;
        delta_render(s->e, l, r, n);
        for (int i = 0; i < n; i++) {
            *out_lr++ = to_i16(l[i]);
            *out_lr++ = to_i16(r[i]);
        }
        frames -= n;
    }
}

/* ── params ─────────────────────────────────────────────────────────────── */

static const ui_key_t *find_key(const char *key) {
    for (int i = 0; i < UI_KEY_COUNT; i++)
        if (strcmp(key, UI_KEYS[i].key) == 0) return &UI_KEYS[i];
    return NULL;
}

/* plain decimal numbers only (no "nan"/"inf" into the engine) */
static int parse_num(const char *val, float *out) {
    const char *p = val;
    while (*p == ' ') p++;
    if (*p == '-' || *p == '+') p++;
    if (*p == '.') p++;
    if (*p < '0' || *p > '9') return 0;
    *out = strtof(val, NULL);
    return 1;
}

/* option name, or its index; -1 if neither */
static int parse_enum(const char *val, const char *const *names, int count) {
    for (int i = 0; i < count; i++)
        if (strcmp(val, names[i]) == 0) return i;
    /* a number and nothing else: preset names may start with one */
    float f;
    char *end;
    if (!parse_num(val, &f) || f < 0.0f || f >= (float)count) return -1;
    strtof(val, &end);
    while (*end == ' ') end++;
    return *end ? -1 : (int)f;
}

static void set_one(synth_t *s, const ui_key_t *k, const char *val) {
    float f;
    int i;
    if (k->type == UI_TRIGGER) {
        if (k->id == UI_RND) rnd_patch(s);
        else set_defaults(s);
        return;
    }
    if (k->type == UI_ENUM) {
        i = parse_enum(val, k->opts, k->nopts);
        if (i < 0) return;
        if (k->id == UI_PRESET)     apply_preset(s, i);
        else if (k->id == UI_WHEEL) { s->wheel = i; send_wheels(s); }
        else                        delta_set(s->e, k->id, (float)i);
        return;
    }
    if (!parse_num(val, &f) || f < -1e6f || f > 1e6f) return;
    if (k->type == UI_INT) f = (float)(int)(f < 0.0f ? f - 0.5f : f + 0.5f);
    delta_set(s->e, k->id, f);               /* the engine clamps */
}

/* ── state ──────────────────────────────────────────────────────────────── */

/* whitespace/newline-tolerant fully-quoted-key extractor */
static int st_get(const char *j, const char *k, char *out, int n) {
    char q[72];
    int ql = snprintf(q, sizeof q, "\"%s\"", k);
    for (const char *p = strstr(j, q); p; p = strstr(p, q)) {
        p += ql;
        const char *v = p;
        while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
        if (*v++ != ':') continue;            /* matched a value, not a key */
        while (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n') v++;
        if (*v++ != '"') return 0;
        int i = 0;
        while (*v && *v != '"' && i < n - 1) out[i++] = *v++;
        out[i] = 0;
        return 1;
    }
    return 0;
}

static void set_state(synth_t *s, const char *json) {
    char v[64];
    /* preset first: it loads a full voice, the keys then override it */
    if (st_get(json, "preset", v, sizeof v)) set_one(s, find_key("preset"), v);
    for (int i = 0; i < UI_KEY_COUNT; i++) {
        const ui_key_t *k = &UI_KEYS[i];
        if (k->type == UI_TRIGGER || k->id == UI_PRESET) continue;
        if (st_get(json, k->key, v, sizeof v)) set_one(s, k, v);
    }
    /* the parked stick has no knob: Random centres it, so the preset cannot tell */
    float y;
    if (st_get(json, "joy_y", v, sizeof v) && parse_num(v, &y)) delta_set(s->e, DP_JOY_Y, y);
    delta_snap(s->e);
}

static void set_param(void *instance, const char *key, const char *val) {
    synth_t *s = instance;
    if (!s || !key || !val) return;
    if (strcmp(key, "state") == 0) { set_state(s, val); return; }
    const ui_key_t *k = find_key(key);
    if (k) set_one(s, k, val);
}

/* ── get_param ──────────────────────────────────────────────────────────── */

/* never hand back a truncated answer */
static int serve_str(char *buf, int buf_len, const char *str) {
    int n = (int)strlen(str);
    if (n >= buf_len) return -1;
    memcpy(buf, str, (size_t)n + 1);
    return n;
}

static int get_value(const synth_t *s, const ui_key_t *k, char *buf, int buf_len) {
    char tmp[32];
    if (k->type == UI_TRIGGER) return -1;
    if (k->id == UI_PRESET) return serve_str(buf, buf_len, k->opts[s->preset]);
    if (k->id == UI_WHEEL)  return serve_str(buf, buf_len, k->opts[s->wheel]);
    float f = delta_get(s->e, k->id);
    if (k->type == UI_ENUM) {
        int i = (int)(f + 0.5f);
        if (i < 0 || i >= k->nopts) i = 0;
        return serve_str(buf, buf_len, k->opts[i]);
    }
    if (k->type == UI_INT) snprintf(tmp, sizeof tmp, "%d", (int)(f < 0.0f ? f - 0.5f : f + 0.5f));
    else                   snprintf(tmp, sizeof tmp, "%.4f", f);
    return serve_str(buf, buf_len, tmp);
}

static int get_state(const synth_t *s, char *buf, int buf_len) {
    int n = 0;
    for (int i = 0; i < UI_KEY_COUNT; i++) {
        char v[64];
        if (get_value(s, &UI_KEYS[i], v, sizeof v) < 0) continue;
        n += snprintf(buf + n, (size_t)(buf_len - n), "%c\"%s\":\"%s\"",
                      n ? ',' : '{', UI_KEYS[i].key, v);
        if (n >= buf_len - 1) return -1;       /* keep room for '}' */
    }
    n += snprintf(buf + n, (size_t)(buf_len - n), ",\"joy_y\":\"%.4f\"", delta_get(s->e, DP_JOY_Y));
    if (n >= buf_len - 1) return -1;
    buf[n++] = '}';
    buf[n] = 0;
    return n;
}

static int get_param(void *instance, const char *key, char *buf, int buf_len) {
    synth_t *s = instance;
    if (!s || !key || !buf || buf_len < 1) return -1;

    /* root knob popups */
    if (strncmp(key, "knob_", 5) == 0) {
        char *end;
        long idx = strtol(key + 5, &end, 10);
        if (idx < 1 || idx > 8) return -1;
        idx--;
        if (strcmp(end, "_name") == 0)  return serve_str(buf, buf_len, ROOT_KNOB_NAMES[idx]);
        if (strcmp(end, "_value") == 0) {
            char tmp[32];
            snprintf(tmp, sizeof tmp, "%.1f", delta_get(s->e, find_key(ROOT_KNOB_KEYS[idx])->id));
            return serve_str(buf, buf_len, tmp);
        }
        return -1;
    }

    if (strcmp(key, "chain_params") == 0) return serve_str(buf, buf_len, CHAIN_PARAMS);
    if (strcmp(key, "ui_hierarchy") == 0) return serve_str(buf, buf_len, UI_HIERARCHY);
    if (strcmp(key, "name") == 0)         return serve_str(buf, buf_len, "Atled");
    if (strcmp(key, "state") == 0)        return get_state(s, buf, buf_len);

    const ui_key_t *k = find_key(key);
    /* CRITICAL: unknown keys -> -1 (returning 0 breaks Master FX editing) */
    return k ? get_value(s, k, buf, buf_len) : -1;
}

/* ── API v2 export ──────────────────────────────────────────────────────── */

typedef struct {
    uint32_t api_version;
    void* (*create_instance)(const char *, const char *);
    void  (*destroy_instance)(void *);
    void  (*on_midi)(void *, const uint8_t *, int, int);
    void  (*set_param)(void *, const char *, const char *);
    int   (*get_param)(void *, const char *, char *, int);
    int   (*get_error)(void *, char *, int);
    void  (*render_block)(void *, int16_t *, int);
} plugin_api_v2_t;

plugin_api_v2_t *move_plugin_init_v2(const void *host) {
    wh_host(host);
    static plugin_api_v2_t api = {
        .api_version      = 2,
        .create_instance  = create_instance,
        .destroy_instance = destroy_instance,
        .on_midi          = on_midi,
        .set_param        = set_param,
        .get_param        = get_param,
        .get_error        = NULL,
        .render_block     = render_block,
    };
    return &api;
}
