/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Changes Copyright (C) 2026 hacha */
/* Lumagraft's half of the contract with the platform (device/unity.c, host/plat_host.c), from fm1-base's template.
 * The picture is the engine's (engine/); app.c the chain and its editing, the panel, the USB camera. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "LUMAGRAFT"
#define APP_SPLASH                       /* the start's own first screen, then its wordmark, moving (app.c, the start) */
void app_splash(void);
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_CANVAS_PX (240u * 70u)       /* the canvas (gfx.c): the panel's parts under the picture */

/* the store: the panel calibration only (the platform's). The app's patches, and what its screen shows, are in plat_data
 * (app.c, slots) */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, the first chain */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);                  /* the first screen, after the splash */
void app_frame(void);                    /* the UI: input and a redraw, about 60 times a second */
void app_input_only(void);               /* between frames: input only */
void app_say(const char *a, const char *b);   /* a short message on the screen */

/* the host simulator's checks (host/plat_host.c "expect"), about the buffer worked on: n (nodes), focus, gap (an empty
 * place open after the focus: 1 the end's, 2 OCT+'s), end (1: that place is the chain's end), buf, out (the buffer sent
 * out), used (bit b: buffer b is drawn), group (the white keys'), pick (0 not picking, 1 adding, 2 changing), cand (the
 * kind picked now), face (0 the knobs, 1 LFO, 2 SEQ, 3 a group's kinds, 4 the slots, 5 what the screen shows, 6 the
 * effects, 7 ENV), target (the knob the LFO, SEQ and ENV pages are about; 4: the ENV page is about the node itself), undos, redos, bpm (tenths);
 * slot (in use, 1..4; 0 none), slotsel (chosen on the page; 5: NEW), slotask (1: OCT- again deletes it), slots (bit s: slot s + 1 has a patch), back (1: undo goes
 * back to the patch before the load), patchkeep (0; remembers the whole patch), patchchanged (1: it is another now);
 * tI node I's kind (engine/lg.h: group * 16 + place), oI (1: it is off; with a key of its own, while
 * that is not held), yI that key (1..3 OP1, OP2, OP3), gI its marks in the chain (1 a key
 * + 2 an LFO + 4 a list), cI the place of the node that has it out now (-1: none), pI how far it has
 * moved (tenths of its cycle), vIK its knob K (e.g. v21, v120; in its
 * units, engine/chain.c: freq 60.0 is 600), lIK that knob's list's length, sIK and hIK its smooth and
 * offset (hundredths), qIKSS its step SS from 01 (q0003: node 0,
 * knob 0, step 3), xIK where the knob is this moment (list and LFO in), fIK its LFO's form, rIK rate (its number
 * in a slot), uIK its cycle in quarters of a beat, aIK and bIK its
 * FROM and TO, kIK its free key, eIK its TO (how far, in units), dIK its DECAY (hundredths of
 * a second), mIK how far it is there (0 not at all, 1 on the way back, 2 there);
 * contrast (its picture's brightest less its darkest, 0..255), flat (1: under 60), brightest, gray (1: no colour), keep
 * (0; remembers the picture), changed (1: it is not the kept one any more);
 * fine (1: every chain is one), fails (chains the engine could not take); pics (pictures made), splash (1: the start's wordmark goes on), show (GLO's second page: fps 1
 * small, 2 in full + load 8 small, 4 in full + 16 MASTER), over (how many of the picture's pixels on the screen the
 * figures over it take), fx (the effects on now, a bit each: its black key's place, 0..10),
 * fxsel (the knobs'), fxval, fxval2 (K1, K2), freeze (1: it slows down, 2: it stands still), keyhits (pictures that were the first with a free key's press), beat (whole ones), fxbeat, fxbeats (tenths of a beat, whole ones, what goes out is away
 * from the true beat: RUSH, REVERSE, ROLL), outkeep (0; remembers what goes out, the effects on it), outchanged (1: it is not that any more), outbright
 * (its brightest), unfree (1: the load's count went wrong once),  vframes (1 once a frame
 * went to the camera), vover (frames too big for it), vlost (in a row, up to now), vq (the JPEG's quality), uidirty
 * (panel rows waiting), lcdbehind (1: the screen more than a picture behind), mixed (bands sent that were not of the
 * picture whose first band went, or had other effects), met (pictures the panel's refresh overtook, once `refresh 1`) */
#define APP_TICK
void app_tick(void);                     /* 1 kHz, in the timer interrupt: the buttons' and keys' presses, PLAY's time */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
/* its own commands: `slowlcd MS` (the screen busy this long after each part it is sent, as the FM-1's: a band about
 * 4 ms; 0 = never busy), `refresh 0|1` (the panel says where its refresh is, 60 Hz, as the FM-1's: a picture
 * goes behind it), `splash 0|1` (1: the start's wordmark, now and at every start from here on; not at all without),
 * `figures 13400602 1033 300` (the load and the rates shown, from here on: the first core's draw, JPEG, screen, wait; the
 * second's two, 0 off; both rates in tenths),
 * `beat 24575.9` (the beat, now), `cam 0|1` (an app has the camera open or not),
 * `hold MS` (the main loop does nothing for that long, as while the flash is written; MIDI that comes meanwhile is
 * taken after it), `through 1` (a picture goes the effects' way out without any too: it must come out the same),
 * `bench` (each node's time, to the console), `jpeg PATH` and `ppm PATH`
 * (the picture sent out, as the camera gets it and as it is) */
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
