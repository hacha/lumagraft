/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The start's wordmark, LUMAGRAFT, 240 x 240, moving: rows of a frame at a time, no picture kept (app.c, the start,
 * times it and sends it). A line of light; at 0 two halves of the word, one white, one a picture, come together along
 * it; at LOGO_HIT they meet, and the blow throws their outlines out; the picture goes over into the white half, one
 * word; at LOGO_GO into its M, onto the first screen, there at LOGO_END. Times in 1/30 s.
 *
 * The letters are polygons (logo_shape.h, tools/gen_logo.py), so a frame needs no room but two rows' work, at any
 * size. */
#pragma once
#include <stdint.h>

#define LOGO_HIT 5.0f
#define LOGO_GO 34.0f
#define LOGO_END 48.0f
#define LOGO_PIC 90u                 /* the letters' own picture: the middle of one of the engine's */
#define LOGO_PIC_X 34u               /* (from this column) */
#define LOGO_LIVE_H 135u             /* the first screen's rows of the picture; the panel's are under them */
#define LOGO_WORK 9700u              /* bytes: a row's work on each core */

typedef struct {
    const uint8_t *y, *c;            /* the letters' picture, LOGO_PIC square: brightness; Cb, Cr by turns */
    const uint8_t *live;             /* the picture of the first screen (lg.h: FB_BYTES); used from LOGO_GO on */
    uint32_t dim;                    /* its light, 256: as it is; 0 black */
    const uint16_t *panel;           /* the panel's 240 x 105, as the screen takes it (0: dark) */
    void *work;                      /* LOGO_WORK bytes, even */
} logo_src_t;

void logo_frame(float t, const logo_src_t *src);   /* the frame at t (< 0: the line alone, y / c / live unused) */
/* rows y0 + from, + from + step ... below y0 + n of that frame, into out (row y0 first); part: 0 / 1, a core each */
void logo_rows(uint32_t y0, uint32_t n, uint32_t from, uint32_t step, uint16_t *out, uint32_t part);
