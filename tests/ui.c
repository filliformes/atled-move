/* ui.c - adapter contract test for Atled.  Build with the engine:
 *   gcc -O2 -Wall -Wextra tests/ui.c src/engine/delta.c -lm -o /tmp/ui
 *   /tmp/ui <dump_dir> && python3 -I tests/check_ui.py <dump_dir>
 * It includes the adapter so it can walk the generated key table. */
#include <math.h>
#include "../src/dsp/atled-move.c"

static plugin_api_v2_t *api;
static int fails, checks;

#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; \
    printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char *get(void *in, const char *key) {
    static char buf[16384];
    int n = api->get_param(in, key, buf, sizeof buf);
    if (n < 0) return "<-1>";
    CHECK(n == (int)strlen(buf), "%s: length %d != strlen", key, n);
    return buf;
}

static void ranges(const ui_key_t *k, float *lo, float *hi) {
    float def;
    delta_range(k->id, lo, hi, &def);
}

static void test_roundtrip(void *in) {
    for (int i = 0; i < UI_KEY_COUNT; i++) {
        const ui_key_t *k = &UI_KEYS[i];
        char v[64], want[64];
        if (k->type == UI_TRIGGER) {
            CHECK(strcmp(get(in, k->key), "<-1>") == 0, "%s: trigger readable", k->key);
            continue;
        }
        if (k->type == UI_ENUM) {
            for (int o = 0; o < k->nopts; o++) {
                api->set_param(in, k->key, k->opts[o]);
                CHECK(strcmp(get(in, k->key), k->opts[o]) == 0, "%s by name %s", k->key, k->opts[o]);
                api->set_param(in, k->key, k->opts[0]);
                snprintf(v, sizeof v, "%d", o);
                api->set_param(in, k->key, v);
                CHECK(strcmp(get(in, k->key), k->opts[o]) == 0, "%s by index %d", k->key, o);
            }
            api->set_param(in, k->key, "bogus");
            api->set_param(in, k->key, "99");
            CHECK(strcmp(get(in, k->key), k->opts[k->nopts - 1]) == 0, "%s: junk changed it", k->key);
            continue;
        }
        float lo, hi;
        ranges(k, &lo, &hi);
        float pts[5] = {lo, hi, 0.5f * (lo + hi), lo - 50.0f, hi + 50.0f};
        for (int p = 0; p < 5; p++) {
            float x = pts[p] < lo ? lo : pts[p] > hi ? hi : pts[p];
            snprintf(v, sizeof v, "%.4f", pts[p]);
            api->set_param(in, k->key, v);
            snprintf(want, sizeof want, k->type == UI_INT ? "%.0f" : "%.4f", x);
            CHECK(fabsf((float)atof(get(in, k->key)) - (float)atof(want)) < 1e-3f,
                  "%s: set %s got %s", k->key, v, get(in, k->key));
        }
        strcpy(want, get(in, k->key));
        api->set_param(in, k->key, "nan");
        api->set_param(in, k->key, "");
        CHECK(strcmp(get(in, k->key), want) == 0, "%s: junk changed it", k->key);
    }
}

/* every parameter away from its default, then state into a new instance */
static void test_state(void) {
    void *a = api->create_instance(".", NULL), *b = api->create_instance(".", NULL);
    /* preset first: setting it later would overwrite the values under test */
    api->set_param(a, "preset", PRESETS[PRESET_COUNT - 1].name);
    for (int i = 0; i < UI_KEY_COUNT; i++) {
        const ui_key_t *k = &UI_KEYS[i];
        char v[64];
        if (k->type == UI_TRIGGER || k->id == UI_PRESET) continue;
        if (k->type == UI_ENUM) { api->set_param(a, k->key, k->opts[k->nopts - 1]); continue; }
        float lo, hi;
        ranges(k, &lo, &hi);
        float x = lo + 0.3f * (hi - lo);
        snprintf(v, sizeof v, "%.1f", x);
        api->set_param(a, k->key, v);
    }
    char st[4096];
    int n = api->get_param(a, "state", st, sizeof st);
    CHECK(n > 0 && n == (int)strlen(st) && st[0] == '{' && st[n - 1] == '}', "state: %d", n);
    printf("state length %d\n", n);
    api->set_param(b, "state", st);
    for (int i = 0; i < UI_KEY_COUNT; i++) {
        const ui_key_t *k = &UI_KEYS[i];
        char va[64];
        if (k->type == UI_TRIGGER) continue;
        strcpy(va, get(a, k->key));
        CHECK(strcmp(va, get(b, k->key)) == 0, "state %s: %s != %s", k->key, va, get(b, k->key));
    }
    /* spaced JSON is accepted too */
    api->set_param(b, "state", "{ \"preset\" : \"Init\",\n \"cutoff\" : \"2.5\" }");
    CHECK(strcmp(get(b, "cutoff"), "2.5000") == 0, "spaced state: %s", get(b, "cutoff"));

    char exact[4096];
    CHECK(api->get_param(a, "state", exact, n + 1) == n, "state: exact-size buffer");
    CHECK(api->get_param(a, "state", exact, n) == -1, "state: one byte short");
    /* Random after any preset comes back whole, the stick a preset parked included */
    for (int p = 0; p < PRESET_COUNT; p++) for (int rnd = 0; rnd < 2; rnd++) {
        api->set_param(a, "preset", PRESETS[p].name);
        if (rnd) api->set_param(a, "rnd_patch", "1");
        CHECK(api->get_param(a, "state", st, sizeof st) > 0, "state of %s", PRESETS[p].name);
        api->set_param(b, "state", st);
        for (int i = 0; i < DP_COUNT; i++)
            CHECK(fabsf(delta_get(((synth_t *)a)->e, i) - delta_get(((synth_t *)b)->e, i)) < 1e-3f, "%s%s: parameter %d lost", PRESETS[p].name, rnd ? " + Random" : "", i);
    }
    /* a preset name this version does not know is not an index */
    api->set_param(b, "preset", "Violins"); api->set_param(b, "preset", "14 Renamed Later");
    CHECK(strcmp(get(b, "preset"), "Violins") == 0, "unknown name loaded %s", get(b, "preset"));
    api->set_param(b, "preset", "3"); CHECK(strcmp(get(b, "preset"), PRESETS[3].name) == 0, "index as text");
    api->destroy_instance(a);
    api->destroy_instance(b);
}

static void test_buffers(void *in) {
    const char *keys[UI_KEY_COUNT + 24];
    char names[16][32];
    int nk = 0;
    for (int i = 0; i < UI_KEY_COUNT; i++) keys[nk++] = UI_KEYS[i].key;
    for (int i = 0; i < 8; i++) {
        snprintf(names[i], 32, "knob_%d_name", i + 1);
        snprintf(names[i + 8], 32, "knob_%d_value", i + 1);
    }
    for (int i = 0; i < 16; i++) keys[nk++] = names[i];
    keys[nk++] = "chain_params"; keys[nk++] = "ui_hierarchy"; keys[nk++] = "state"; keys[nk++] = "name";
    static char big[16384], small[16384];
    for (int i = 0; i < nk; i++) {
        int n = api->get_param(in, keys[i], big, sizeof big);
        if (n < 0) continue;
        for (int len = 0; len <= n + 1; len += (n > 64 && len > 8 && len < n - 8) ? 97 : 1) {
            memset(small, 0x55, sizeof small);
            int m = api->get_param(in, keys[i], small, len);
            CHECK(small[len] == 0x55, "%s: overflow at %d", keys[i], len);
            CHECK(len > n ? m == n : m == -1, "%s: len %d returned %d (full %d)", keys[i], len, m, n);
        }
    }
}

static void test_misc(void *in) {
    CHECK(strcmp(get(in, "nope"), "<-1>") == 0, "unknown key");
    CHECK(strcmp(get(in, "knob_9_name"), "<-1>") == 0, "knob 9");
    CHECK(strcmp(get(in, "knob_0_value"), "<-1>") == 0, "knob 0");
    CHECK(strcmp(get(in, "knob_1_foo"), "<-1>") == 0, "knob suffix");
    CHECK(strcmp(get(in, "knob_1_name"), "Cutoff Freq") == 0, "knob 1 name");
    CHECK(strcmp(get(in, "name"), "Atled") == 0, "name");

    api->set_param(in, "volume", "3.0");
    api->set_param(in, "wheel", "Noise");
    api->set_param(in, "cutoff", "1.0");
    api->set_param(in, "preset", "Init");
    CHECK(strcmp(get(in, "volume"), "3.0000") == 0, "preset changed volume");
    CHECK(strcmp(get(in, "wheel"), "Noise") == 0, "preset changed wheel");
    CHECK(strcmp(get(in, "cutoff"), "1.0000") != 0, "preset did not load");
    api->set_param(in, "init", "1");
    CHECK(strcmp(get(in, "volume"), "8.0000") == 0, "init volume %s", get(in, "volume"));
    CHECK(strcmp(get(in, "wheel"), "MG") == 0, "init wheel");

    for (int i = 0; i < 2000; i++) {
        api->set_param(in, "rnd_patch", "1");
        float feet = 0;
        const char *f[4] = {"sg16", "sg8", "sg4", "sg2"};
        for (int j = 0; j < 4; j++) { float v = (float)atof(get(in, f[j])); if (v > feet) feet = v; }
        float sy = (float)atof(get(in, "synth_vol")), sn = (float)atof(get(in, "strings_vol"));
        CHECK(feet >= 6.0f, "rnd %d: no footage", i);
        CHECK(sy >= 7.0f || sn >= 7.0f, "rnd %d: volumes %.1f %.1f", i, sy, sn);
    }
}

/* smoke: MIDI and render must not crash, odd block sizes included */
static void test_midi_render(void *in) {
    static int16_t out[2 * 512];
    const uint8_t msgs[][3] = {
        {0x90, 60, 100}, {0xB0, 64, 127}, {0x80, 60, 0}, {0x90, 60, 90}, {0x90, 64, 0},
        {0xB0, 64, 0}, {0xE0, 0, 127}, {0xB0, 1, 127}, {0xA0, 60, 50}, {0xD0, 40, 0},
        {0xB0, 123, 0}, {0xB0, 120, 0}};
    for (unsigned i = 0; i < sizeof msgs / sizeof msgs[0]; i++) {
        api->on_midi(in, msgs[i], 3, 0);
        api->render_block(in, out, 128);
    }
    api->on_midi(in, msgs[0], 1, 0);
    api->render_block(in, out, 1);
    api->render_block(in, out, 512);
    api->render_block(in, out, 0);
    checks++;
}

int main(int argc, char **argv) {
    api = move_plugin_init_v2(NULL);
    void *in = api->create_instance(".", NULL);
    if (!in) return 1;
    if (argc > 1) {
        const char *keys[2] = {"chain_params", "ui_hierarchy"};
        for (int i = 0; i < 2; i++) {
            char path[512];
            snprintf(path, sizeof path, "%s/%s.json", argv[1], keys[i]);
            FILE *f = fopen(path, "w");
            if (!f) { perror(path); return 1; }
            fputs(get(in, keys[i]), f);
            fclose(f);
            printf("%s: %zu bytes\n", keys[i], strlen(get(in, keys[i])));
        }
    }
    test_misc(in);
    test_roundtrip(in);
    test_state();
    test_buffers(in);
    test_midi_render(in);
    api->destroy_instance(in);
    printf("%d checks, %d failures\n", checks, fails);
    return fails != 0;
}
