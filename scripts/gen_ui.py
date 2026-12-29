#!/usr/bin/env python3
"""Single source of the parameter list, pages and root knobs.

Writes src/module.json and src/dsp/ui_tables.h.  Preset names are read from
src/dsp/presets.h.  Run:  python -I scripts/gen_ui.py          (write)
                          python -I scripts/gen_ui.py --check  (fail if stale)
Do not edit the two generated files by hand.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = "0.1.0"
MIN_HOST = "1.9.0"    # knobs go on from the value the module reports; same value in the Schwung catalog
DESCRIPTION = ("Korg Delta DL-50 strings synthesizer (1979), modelled from its "
               "service manual: paraphonic 49-key strings and synth with VCF and ensemble")


def preset_names():
    src = (ROOT / "src/dsp/presets.h").read_text(encoding="utf-8")
    src = re.sub(r"/\*.*?\*/|//[^\n]*", "", src, flags=re.S)
    names = re.findall(r'\{\s*"([^"\n]*)"\s*,\s*SET\s*\(', src)
    if not names:
        sys.exit("gen_ui: no presets found in presets.h")
    if len(set(names)) != len(names) or any("\\" in n or not n.isascii() for n in names):
        sys.exit("gen_ui: preset names must be unique plain ASCII")
    return names


def knob(key, name, short, default, lo=0, hi=10, dp=None):
    return dict(key=key, dp=dp or "DP_" + key.upper(), json=dict(
        key=key, name=name, short_name=short, type="float", min=lo, max=hi,
        step=0.1, display_format="%.1f", default=default))


def enum(key, name, short, options, default=None, dp=None):
    j = dict(key=key, name=name, short_name=short, type="enum", options=options)
    if default is not None:
        j["default"] = options[default]
    return dict(key=key, dp=dp or "DP_" + key.upper(), json=j)


def trigger(key, name, short, dp):
    return dict(key=key, dp=dp, json=dict(key=key, name=name, short_name=short, access="write"))


OFF_ON = ["Off", "On"]
TRIG = ["Single", "Multiple"]
NAMES = preset_names()

PARAMS = [
    knob("sg16", "16'", "16'", 0),
    knob("sg8", "8'", "8'", 8),
    knob("sg4", "4'", "4'", 0),
    knob("sg2", "2'", "2'", 0),
    knob("noise", "White Noise", "NOISE", 0),
    knob("cutoff", "Cutoff Freq", "FREQ", 6),
    knob("reso", "Resonance", "RES", 2),
    knob("eg_depth", "EG Depth", "EG", 0, -5, 5),
    enum("filter_mode", "Filter Mode", "MODE", ["Lowpass", "Bandpass"], 0),
    enum("kbd_follow", "KBD Follower", "KBD", OFF_ON, 1),
    knob("attack", "Attack", "A", 0),
    knob("decay", "Decay", "D", 5),
    knob("sustain", "Sustain", "S", 10),
    knob("release", "Release", "R", 3),
    enum("vca_mode", "VCA EG Mode", "VCA", ["EG", "Gate"], 0),
    enum("trig", "Trigger Mode", "TRIG", TRIG, 0),
    knob("oct_bal", "Oct Balance", "BAL", 5),
    knob("s_attack", "Str Attack", "SATK", 2),
    knob("s_release", "Str Release", "SREL", 4),
    enum("s_trig", "Str Trigger", "STRIG", TRIG, 0),
    knob("eq_low", "EQ Low", "EQLO", 0, -5, 5),
    knob("eq_high", "EQ High", "EQHI", 0, -5, 5),
    dict(key="tune", dp="DP_TUNE", json=dict(
        key="tune", name="Tune", short_name="TUNE", type="int", min=-100, max=100,
        step=1, unit="ct", default=0)),
    enum("octave", "Octave", "OCT", ["Normal", "Up"], 0),
    knob("vib_depth", "Vibrato Depth", "VIB", 0),
    knob("mg_speed", "MG Speed", "MG", 4),
    knob("fm_depth", "FM Depth", "FM", 3),
    knob("fcm_depth", "fcM Depth", "FCM", 0),
    enum("joy_sg", "Joy SG", "JSG", OFF_ON, 1),
    enum("joy_vcf", "Joy VCF", "JVCF", OFF_ON, 0),
    knob("synth_vol", "Synthesizer", "SYNTH", 8),
    knob("strings_vol", "Strings", "STRNG", 8),
    knob("volume", "Volume", "VOL", 8),
    knob("width", "Ens. Width", "WIDTH", 0),
    knob("drift", "Drift", "DRIFT", 0),
    enum("vib_delay", "Vib Delay", "VDLY", OFF_ON, 0),
    enum("key_delay", "Key Delay", "KDLY", OFF_ON, 0),
    enum("preset", "Patch", "PATCH", NAMES, dp="UI_PRESET"),
    trigger("rnd_patch", "Random", "RND", "UI_RND"),
    trigger("init", "Init", "INIT", "UI_INIT"),
    enum("wheel", "Wheel", "WHEEL", ["MG", "Noise"], 0, dp="UI_WHEEL"),
]

ROOT_KNOBS = ["cutoff", "reso", "eg_depth", "attack", "release", "synth_vol", "strings_vol", "s_attack"]

PAGES = [
    ("sg", "Signal Gen", "sg16 sg8 sg4 sg2 noise octave tune filter_mode"),
    ("vcf", "VCF", "cutoff reso eg_depth filter_mode kbd_follow joy_vcf fcm_depth noise"),
    ("env", "Envelope", "attack decay sustain release vca_mode trig eg_depth synth_vol"),
    ("strings", "Strings", "oct_bal s_attack s_release s_trig eq_low eq_high strings_vol width"),
    ("mod", "Joystick / MG", "fm_depth fcm_depth joy_sg joy_vcf vib_depth mg_speed vib_delay key_delay"),
    ("patch", "Patch", "preset rnd_patch init volume synth_vol strings_vol drift wheel"),
]


def hierarchy():
    levels = {"root": {"name": "Atled", "knobs": ROOT_KNOBS,
                       "params": [{"level": k, "label": n} for k, n, _ in PAGES]}}
    for key, name, keys in PAGES:
        levels[key] = {"name": name, "knobs": keys.split()[:8], "params": keys.split()}
    return {"modes": None, "levels": levels}


def compact(obj):
    return json.dumps(obj, separators=(",", ":"))


def cstr(text):
    return json.dumps(text)


def build():
    chain = [p["json"] for p in PARAMS]
    hier = hierarchy()
    by_key = {p["key"]: p for p in PARAMS}
    for level in hier["levels"].values():
        for k in level["knobs"] + [x for x in level["params"] if isinstance(x, str)]:
            assert k in by_key, k

    module = {
        "id": "atled-move", "name": "Atled", "version": VERSION, "api_version": 2, "min_host_version": MIN_HOST,
        "component_type": "sound_generator", "description": DESCRIPTION,
        "author": "Filliformes", "abbrev": "Atled", "dsp": "dsp.so",
        "capabilities": {
            "audio_out": True, "midi_in": True, "chainable": True,
            "component_type": "sound_generator",
            "ui_hierarchy": hier, "chain_params": chain,
        },
    }

    h = ["/* GENERATED by scripts/gen_ui.py - do not edit. */",
         "#ifndef ATLED_UI_TABLES_H", "#define ATLED_UI_TABLES_H", "",
         "/* keys that are not engine parameters (DP_* are >= 0) */",
         "enum { UI_PRESET = -1, UI_WHEEL = -2, UI_RND = -3, UI_INIT = -4 };",
         "enum { UI_FLOAT, UI_INT, UI_ENUM, UI_TRIGGER };",
         "#define UI_PRESET_COUNT %d" % len(NAMES), ""]
    for p in PARAMS:
        if p["json"].get("type") == "enum" and p["key"] != "preset":
            h.append("static const char *const OPT_%s[] = {%s};" %
                     (p["key"].upper(), ", ".join(map(cstr, p["json"]["options"]))))
    h.append("static const char *const OPT_PRESET[] = {%s};" % ", ".join(map(cstr, NAMES)))
    h += ["", "typedef struct {", "    const char *key;", "    int id, type;",
          "    const char *const *opts;", "    int nopts;", "} ui_key_t;", "",
          "static const ui_key_t UI_KEYS[] = {"]
    for p in PARAMS:
        kind = p["json"].get("type")
        t = {"float": "UI_FLOAT", "int": "UI_INT", "enum": "UI_ENUM", None: "UI_TRIGGER"}[kind]
        opts, n = ("OPT_" + p["key"].upper(), len(p["json"]["options"])) if kind == "enum" else ("0", 0)
        h.append("    { %s, %s, %s, %s, %d }," % (cstr(p["key"]), p["dp"], t, opts, n))
    h += ["};", "#define UI_KEY_COUNT ((int)(sizeof UI_KEYS / sizeof UI_KEYS[0]))", "",
          "/* root knob popups, same order as root.knobs */",
          "static const char *const ROOT_KNOB_KEYS[8] = {%s};" % ", ".join(map(cstr, ROOT_KNOBS)),
          "static const char *const ROOT_KNOB_NAMES[8] = {%s};" %
          ", ".join(cstr(by_key[k]["json"]["name"]) for k in ROOT_KNOBS), "",
          "static const char CHAIN_PARAMS[] =", ' "["']
    for i, c in enumerate(chain):
        h.append(" " + cstr(compact(c) + ("," if i < len(chain) - 1 else "")))
    h += [' "]";', "", "static const char UI_HIERARCHY[] =", ' "{\\"modes\\":null,\\"levels\\":{"']
    levels = list(hier["levels"].items())
    for i, (k, v) in enumerate(levels):
        h.append(" " + cstr('"%s":%s%s' % (k, compact(v), "," if i < len(levels) - 1 else "")))
    h += [' "}}";', "", "#endif", ""]

    return {ROOT / "src/module.json": json.dumps(module, indent=2) + "\n",
            ROOT / "src/dsp/ui_tables.h": "\n".join(h)}


def main():
    check = "--check" in sys.argv[1:]
    stale = []
    for path, text in build().items():
        if check:
            if not path.exists() or path.read_text(encoding="utf-8") != text:
                stale.append(path.name)
        else:
            path.write_text(text, encoding="utf-8", newline="\n")
            print("wrote", path.relative_to(ROOT).as_posix())
    if stale:
        sys.exit("gen_ui: stale, re-run scripts/gen_ui.py: " + ", ".join(stale))


if __name__ == "__main__":
    main()
