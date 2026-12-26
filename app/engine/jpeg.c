/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The picture as a JPEG (lg.h): Synthesthetic's encoder (vjpeg.c, its own unit here at -O2), the frame in rows, one
 * encoder a core. */
#include <stdint.h>
#include "lg.h"
#include "vjpeg.c"

static vjpeg_t enc[2];
static vjpeg_src_t jsrc, fsrc[2];            /* the picture; a core's rows of it with the effects */
static const lg_out_t *jout;

int32_t lg_jpeg_head(const uint8_t *px, const lg_out_t *o, uint32_t quality, uint8_t *out, uint32_t cap)
{
    uint32_t t, i;
    int32_t n;
    jsrc.px = px;
    jsrc.cx = px + FB_N;
    jsrc.lut = 0;
    jsrc.w = FB_W;
    jsrc.h = FB_H;
    jsrc.pitch = FB_W;
    jsrc.zoom = 2;
    jsrc.yield = 0;
    jsrc.ow = jsrc.oh = jsrc.ox = jsrc.oy = 0;
    jout = o;
    fsrc[0] = fsrc[1] = jsrc;
    n = vjpeg_head(&enc[0], &jsrc, quality, out, cap);
    for (t = 0; t < 2u; t++)                 /* the second core's encoder: the same tables */
        for (i = 0; i < 64u; i++) {
            enc[1].qt[t][i] = enc[0].qt[t][i];
            enc[1].recip[t][i] = enc[0].recip[t][i];
        }
    return n;
}

int32_t lg_jpeg_row(uint32_t e, uint32_t row, uint8_t *tmp, uint8_t *out, uint32_t cap)
{
    uint32_t y = row * 8u, n = FB_H - y < 8u ? FB_H - y : 8u;
    vjpeg_src_t *s = &fsrc[e &= 1u];
    if (!jout->on)
        return vjpeg_row2(&enc[e], &jsrc, row, out, cap);
    lg_out_rows(jout, jsrc.px, y, n, tmp);
    s->px = tmp;                             /* (those rows as a picture of their own: its first MCU row) */
    s->cx = s->px + n * FB_W;
    s->h = n;
    return vjpeg_row2(&enc[e], s, 0, out, cap);
}
