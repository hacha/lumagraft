/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* Lumagraft's engine: a chain of small nodes makes a picture, 160 x 90 (16:9; the USB camera gets it doubled, 320 x
 * 180).
 *
 * A chain is a list of nodes in the order they act, the way a stack calculator reads: a source puts a picture on the
 * stack; a geometry or a color node changes the picture on top; a blend or a modulate node takes the top picture off
 * and works it into the one under it. So  osc rot noi sca mod col  is an osc, turned, bent by a scaled noise, coloured.
 * Whatever comes between a source and the node that takes its picture is that picture's own (a branch, in brackets on
 * the panel). A chain starts with a source and leaves one picture.
 *
 *   source     what a point of the plane looks like (o0..o3: a buffer's last picture; its own: the frame before)
 *   geometry   moves the points of everything before it in its picture
 *   color      changes the colours
 *   blend      two pictures to one
 *   modulate   the top picture's red and green move the points of the one under it
 *
 * The names, the arguments and what they do follow hydra's functions; the arithmetic is written for this machine. One
 * thing differs on purpose: the picture's sides are not stretched to 1 x 1 (a circle is round, a turn keeps its shape).
 *
 * A frame of a buffer (app.c drives it):
 *   lg_advance(node, dt)   each node's own movement (its speeds), kept in the node
 *   lg_prepare(...)        once, on the first core: the chain as a list of row operations
 *   lg_rows(a, b, part, n) rows of the picture, split between the two cores: only reads that list
 * A picture is kept as brightness (a byte a pixel), then colour (two bytes for each two pixels across: Cb, Cr). */
#pragma once
#include <stdint.h>

#define FB_W 160u
#define FB_H 90u
#define FB_N (FB_W * FB_H)
#define FB_BYTES (2u * FB_N)     /* the brightness plane, then the colour plane */

#define LG_MAX 24u               /* nodes in a chain */
#define LG_STACK 4u              /* pictures on the stack: a branch in a branch in a branch */
#define LG_NP 4u                 /* a node's knobs, at most */
#define LG_BUFS 4u

/* a node's kind: its group (a black key) << 4 | its place there (a white key) */
enum { GR_SOURCE, GR_GEOMETRY, GR_COLOR, GR_BLEND, GR_MODULATE, GR_N };
#define LG_GROUP(type) ((uint32_t)(type) >> 4)
#define LG_BINARY(type) (LG_GROUP(type) >= GR_BLEND)
enum { ND_OSC, ND_NOISE, ND_NOISE1, ND_VORONOI, ND_SHAPE, ND_GRADIENT, ND_SOLID, ND_O0, ND_O1, ND_O2, ND_O3,
       ND_ROTATE = 0x10, ND_SCALE, ND_PIXELATE, ND_REPEAT, ND_MREPEAT, ND_KALEID, ND_SCROLL, ND_MIRROR,
       ND_BRIGHTNESS = 0x20, ND_CONTRAST, ND_SATURATE, ND_HUE, ND_COLOR, ND_COLORAMA, ND_POSTERIZE, ND_THRESH,
       ND_INVERT, ND_LUMA, ND_SHIFT,
       ND_BLEND = 0x30, ND_LAYER, ND_ADD, ND_SUB, ND_MULT, ND_DIFF, ND_SCREEN, ND_MASK,
       ND_MODULATE = 0x40, ND_MODROTATE, ND_MODSCALE };

/* A knob's value is a whole number of its units, 1/per each: tenths for the frequencies and scales that go far, else
 * hundredths, or whole numbers. A click is one unit wherever the value is (the last figure shown moves by one).
 * The kind is how the value lies along its bar (and what the knob of a patch saved as version 1, 0..127, meant):
 *   LIN  lo..hi evenly      SQR  lo..hi, wide at the bottom
 *   BIP  -hi..hi, 0 in the middle      BIQ  the same, wide around 0      OCT  as many times 1 as it goes into it, 1 in
 *   the middle      INT  whole numbers      ENUM  a name (the value: its place) */
enum { PK_NONE, PK_LIN, PK_SQR, PK_BIP, PK_BIQ, PK_OCT, PK_INT, PK_ENUM };
typedef struct {
    const char *name;
    uint8_t kind;
    int16_t per, lo, hi, def;    /* units in 1; the rest in units */
    int16_t per2;                /* the units a patch saved as version 2 has it in */
    float old;                   /* version 1's top (OCT: in octaves) */
    const char *const *names;    /* PK_ENUM */
} lg_param_t;
typedef struct {
    const char *name, *tag;      /* tag: the short name */
    lg_param_t p[LG_NP];
} lg_def_t;
const lg_def_t *lg_def(uint32_t type);
uint32_t lg_group_n(uint32_t group);         /* how many kinds it has */
extern const char *const LG_GROUP_NAME[GR_N];
static inline float lg_value(const lg_param_t *p, float units) { return units / (float)p->per; }
float lg_place(const lg_param_t *p, float units);   /* where it lies along its bar, 0..1 */
int32_t lg_from_v1(const lg_param_t *p, float place);   /* a version 1 knob's place (0..127, or 0.. its last), in units */

typedef struct {
    uint8_t type, off;
    float v[LG_NP];              /* the knobs' values now (sequences, glides and LFOs in) */
    float ph[2];                 /* its movement so far */
} lg_node_t;

void lg_init(void);
void lg_advance(lg_node_t *n, float dt);
/* the chain n[0..count) into out (FB_BYTES); bufs: the four buffers' pictures now, gray: bit i = buffer i has no
 * colour. -> 1: this picture has no colour */
int lg_prepare(const lg_node_t *n, uint32_t count, uint8_t *out, const uint8_t *const bufs[LG_BUFS], uint32_t gray);
void lg_rows(uint32_t a, uint32_t b, uint32_t part, uint32_t n);
extern uint32_t lg_fails;        /* chains that did not fit the engine's lists (none should) */

/* The effects of what goes out (engine/out.c). lg_out_set: once for a picture, what they are into maps; lg_out_rows: rows
 * y .. y + n - 1 of picture px through them, brightness to to[0 .. n * FB_W), colour to to[n * FB_W ..). With `on` 0 there
 * is nothing to do: read the picture itself */
typedef struct {
    uint8_t on;
    uint8_t white;                   /* 1: all of it white */
    uint16_t dim;                    /* its light, 256: as it is; 0 black */
    int16_t dx, dy;                  /* moved, round */
    uint8_t block;                   /* in blocks this wide (1: none) */
    uint8_t mirror;                  /* 1: its left half on both sides; 2: its upper half; 3: both */
    uint8_t tear;                    /* strips of rows moved sideways: how many, how far, 0..100 */
    uint32_t seed;                   /* which strips: another number, others */
} lg_fx_t;
typedef struct {
    uint8_t on, white;
    uint16_t dim;
    uint8_t col[FB_W], row[FB_H];    /* the column (row) of the picture each one shows */
    uint8_t tear[FB_H], ctear[FB_H]; /* how far a row's brightness, its colour, are moved round (even) */
} lg_out_t;
void lg_out_set(lg_out_t *o, const lg_fx_t *f);
void lg_out_rows(const lg_out_t *o, const uint8_t *px, uint32_t y, uint32_t n, uint8_t *to);
#define LG_OUT_ROOM (16u * FB_W)             /* 8 rows */
/* SMEAR, the one that is in the picture itself: the frame before, `old`, faded to keep / 256 and grown from the middle by
 * grow / 65536, where it is still the brighter one. jit: 0..65535, another each time (growth under a pixel); tmp:
 * LG_OUT_ROOM bytes to work in */
void lg_smear(uint8_t *px, const uint8_t *old, uint32_t keep, uint32_t grow, uint32_t jit, uint8_t *tmp);

/* the JPEG (engine/jpeg.c: Synthesthetic's encoder, in rows): the picture doubled to 320 x 180, a restart marker
 * between MCU rows so the two cores can each take rows; o: the effects it goes through (they stay as they are until its
 * last row is done) */
#define LG_JPEG_ROWS ((FB_H * 2u + 15u) / 16u)
int32_t lg_jpeg_head(const uint8_t *px, const lg_out_t *o, uint32_t quality, uint8_t *out, uint32_t cap);   /* -> bytes,
                                                                                                    * -1 over */
int32_t lg_jpeg_row(uint32_t enc, uint32_t row, uint8_t *tmp, uint8_t *out, uint32_t cap);   /* encoder 0 / 1 (a core
                                              * each); tmp: LG_OUT_ROOM bytes of its own to work in, if o is on */
