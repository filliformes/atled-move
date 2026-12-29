/* usb_wheels.h - pitch and mod wheels of a USB keyboard, whatever its channel.
 * Author: Filliformes   License: MIT
 *
 * Why: Move plays a USB keyboard on the selected track and echoes its NOTES on
 * that track's channel, but never its pitch bend or CC1.  Schwung (1.9.4) hands
 * those to a slot only if the keyboard already sends on the slot's channel, so
 * with a keyboard on channel 1 and the synth in slot 2, notes play and the
 * wheels do nothing.
 *
 * So the wheels are read straight from MIDI_IN (host->mapped_memory), and only
 * followed while the keyboard plays this synth: a key seen on USB must reach us
 * as a note within WH_MATCH_MS.  A key that does not reach us means the keyboard
 * now plays another track, and its wheels are let go.
 *
 * render_block and on_midi both run on Schwung's SPI callback, which is also the
 * thread that writes MIDI_IN: no race, no lock.  Read only.
 */
#ifndef USB_WHEELS_H
#define USB_WHEELS_H

#include <stdint.h>
#include <string.h>
#include <time.h>

/* First fields of Schwung's host_api_v1_t (host/plugin_api_v1.h) */
typedef struct {
    uint32_t api_version;
    int sample_rate, frames_per_block;
    uint8_t *mapped_memory;
    int audio_out_offset, audio_in_offset;
} wh_host_t;

#define WH_IN_OFFSET 2048      /* MIDI_IN: 31 x (4 bytes USB-MIDI + 4 timestamp) */
#define WH_SLOTS     31
#define WH_BYTES     (WH_SLOTS * 8)
#define WH_KEYS      16
#define WH_MATCH_MS  60        /* keyboard to echoed note: a few 2.9 ms frames */
#define WH_GAP_MS    50        /* an idle slot is not rendered: events were missed */

typedef struct { uint8_t note, vel, ch, used; uint32_t t; } wh_key_t;

typedef struct {
    const uint8_t *in;         /* NULL: not available, only on_midi counts */
    uint8_t  prev[WH_BYTES];   /* MIDI_IN at the last look; it keeps old events */
    int      started, follow;  /* followed channel, -1 = none */
    uint32_t last;
    float    bend[16], mod[16];
    wh_key_t key[WH_KEYS];
    int      nkey;             /* ring head */
} usb_wheels_t;

static const uint8_t *g_wh_in;

static void wh_host(const void *host) {
    const wh_host_t *h = host;
    /* the layout this was read from, or nothing */
    g_wh_in = (h && h->api_version == 1 && h->mapped_memory && h->audio_out_offset == 256 &&
               h->audio_in_offset == 2304) ? h->mapped_memory + WH_IN_OFFSET : NULL;
}

#ifndef WH_NOW
static uint32_t wh_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);       /* vDSO, no system call */
    return (uint32_t)ts.tv_sec * 1000u + (uint32_t)(ts.tv_nsec / 1000000);
}
#define WH_NOW() wh_now()
#endif

static void wh_init(usb_wheels_t *w) {
    memset(w, 0, sizeof *w);
    w->in = g_wh_in;
    w->follow = -1;
}

/* time of an event, little endian, always rising */
static uint32_t wh_stamp(const uint8_t *e) {
    return e[4] | (uint32_t)e[5] << 8 | (uint32_t)e[6] << 16 | (uint32_t)e[7] << 24;
}

/* Take in what is new in MIDI_IN. */
static void wh_scan(usb_wheels_t *w) {
    if (!w->in) return;
    uint8_t cur[WH_BYTES];
    uint32_t now = WH_NOW();
    memcpy(cur, w->in, sizeof cur);
    if (!w->started) {                         /* what is there now is old */
        w->started = 1;
        w->last = now;
        memcpy(w->prev, cur, sizeof cur);
        return;
    }
    if (now - w->last > WH_GAP_MS)             /* the pitch wheel springs back; */
        memset(w->bend, 0, sizeof w->bend);    /* its return may have been missed */
    w->last = now;

    /* what is new, oldest first: the slots are not in the order of time once the
     * synth has slept, and the last position of a wheel is the one that counts */
    int idx[WH_SLOTS], n = 0;
    for (int i = 0; i < WH_BYTES; i += 8) {
        const uint8_t *e = cur + i;
        int seen = 0;
        if ((e[0] >> 4) != 2 || (e[0] & 0x0F) != (e[1] >> 4) || ((e[2] | e[3]) & 0x80)) continue;
        int type = e[1] & 0xF0;
        if (type != 0x90 && type != 0xB0 && type != 0xE0) continue;
        for (int j = 0; j < WH_BYTES && !seen; j += 8) seen = memcmp(w->prev + j, e, 8) == 0;
        if (seen) continue;
        int k = n++;
        while (k > 0 && (int32_t)(wh_stamp(cur + idx[k - 1]) - wh_stamp(e)) > 0) { idx[k] = idx[k - 1]; k--; }
        idx[k] = i;
    }
    for (int i = 0; i < n; i++) {
        const uint8_t *e = cur + idx[i];
        int ch = e[1] & 0x0F, type = e[1] & 0xF0;
        if (type == 0xE0) w->bend[ch] = (float)(((e[3] << 7) | e[2]) - 8192) / 8192.0f;
        else if (type == 0xB0) { if (e[2] == 1) w->mod[ch] = (float)e[3] / 127.0f; }
        else if (e[3] > 0 && e[2] >= 10) {     /* 0..9: Schwung drops them */
            w->key[w->nkey] = (wh_key_t){e[2], e[3], (uint8_t)ch, 0, now};
            w->nkey = (w->nkey + 1) % WH_KEYS;
        }
    }
    memcpy(w->prev, cur, sizeof cur);

    for (int i = 0; i < WH_KEYS; i++) {
        wh_key_t *k = &w->key[i];
        if (!k->vel || now - k->t <= WH_MATCH_MS) continue;
        if (!k->used && k->ch == w->follow) w->follow = -1;
        k->vel = 0;
    }
}

/* A note reached the synth: was it a key of the USB keyboard?  Same note, or
 * same velocity when the slot is transposed. */
static void wh_note(usb_wheels_t *w, int note, int vel) {
    if (!w->in) return;
    wh_scan(w);
    wh_key_t *hit = NULL;
    for (int pass = 0; pass < 2 && !hit; pass++)
        for (int i = 0; i < WH_KEYS && !hit; i++) {
            wh_key_t *k = &w->key[i];
            if (k->vel && !k->used && (pass ? k->vel == vel : k->note == note)) hit = k;
        }
    if (!hit) return;
    hit->used = 1;
    w->follow = hit->ch;
}

#endif
