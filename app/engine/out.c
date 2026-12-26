/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The effects of what goes out (lg.h): a picture's rows as they are read for the screen or for the JPEG, never the
 * picture itself: a chain that reads its own last frame has nothing of them in it. Mirror, blocks and shake are one axis
 * at a time (a map of the columns, one of the rows), a torn row is its columns moved round. SMEAR alone is worked into
 * the picture (its trails need the frame before, and there is no room for one more). */
#include <stdint.h>
#include "plat.h"
#include "lg.h"

static uint32_t mix32(uint32_t x)
{
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    return x ^ x >> 15;
}

static inline uint8_t fade(uint32_t c, uint32_t k)   /* a Cb or Cr k / 256 as strong (towards 128 both ways, no division) */
{
    int32_t v = ((int32_t)c - 128) * (int32_t)k;
    return (uint8_t)(128 + ((v + (v >> 31 & 255)) >> 8));
}

static void axis(uint8_t *map, int32_t n, int32_t by, int32_t block, int mirror)   /* where each column (row) is read */
{
    int32_t i, s, mid = n / 2;
    for (i = 0; i < n; i++) {
        s = (i - by) % n;                    /* moved, what leaves on one side comes in on the other */
        if (s < 0)
            s += n;
        if (block > 1) {                     /* (blocks from the middle out: a mirror's halves stay alike) */
            s -= mid;
            s = (s >= 0 ? s / block : -((block - 1 - s) / block)) * block + block / 2 + mid;
            s = s < 0 ? 0 : s >= n ? n - 1 : s;
        }
        if (mirror && s >= mid)
            s = n - 1 - s;
        map[i] = (uint8_t)s;
    }
}

void lg_out_set(lg_out_t *o, const lg_fx_t *f)
{
    uint32_t y, i, h;
    o->on = f->on;
    if (!f->on)
        return;
    o->dim = f->dim;
    o->white = f->white;
    axis(o->col, (int32_t)FB_W, f->dx, f->block, f->mirror & 1);
    axis(o->row, (int32_t)FB_H, f->dy, f->block, f->mirror & 2);
    for (y = 0; y < FB_H; y++)
        o->tear[y] = o->ctear[y] = 0;
    for (y = 0, i = 0; f->tear && y < FB_H; i++) {   /* strips of 2 to 9 rows: more of them torn, and further, with more */
        uint32_t t = 0, c = 0, n;
        h = mix32(f->seed * 0x9E3779B1u ^ (i + 1u) * 0x85EBCA77u);
        n = 2u + (h & 7u);
        if ((h >> 3) % 100u < f->tear) {
            t = 2u * ((h >> 10) % (f->tear / 2u + 2u));
            t = h >> 30 & 1u ? FB_W - 2u - t : t;   /* (either way) */
            c = (t + 4u * (h >> 24 & 3u)) % FB_W;    /* its colour a little further */
        }
        for (; n-- && y < FB_H; y++) {
            o->tear[y] = (uint8_t)t;
            o->ctear[y] = (uint8_t)c;
        }
    }
}

void lg_out_rows(const lg_out_t *o, const uint8_t *px, uint32_t y, uint32_t n, uint8_t *to)
{
    uint32_t r, x, i;
    for (r = 0; r < n; r++) {
        const uint8_t *s = px + o->row[y + r] * FB_W, *c = s + FB_N, *m;
        uint8_t *a = to + r * FB_W, *b = a + n * FB_W;
        uint32_t t = o->tear[y + r];
        if (o->white || !o->dim) {
            for (x = 0; x < FB_W; x++) {
                a[x] = o->white ? 255u : 0u;
                b[x] = 128u;
            }
            continue;
        }
        m = o->col + t;
        for (x = 0; x < FB_W - t; x++)
            a[x] = s[m[x]];
        for (m = o->col; x < FB_W; x++)
            a[x] = s[*m++];
        i = o->ctear[y + r];                 /* (the colour is a Cb and a Cr for each two pixels: they stay together) */
        for (x = 0; x < FB_W; x += 2u) {
            const uint8_t *p = c + (o->col[i] & ~1u);
            b[x] = p[0];
            b[x + 1u] = p[1];
            i = i + 2u < FB_W ? i + 2u : 0u;
        }
        if (o->dim < 256u)
            for (x = 0; x < FB_W; x++) {
                a[x] = (uint8_t)(a[x] * o->dim >> 8);
                b[x] = fade(b[x], o->dim);
            }
    }
}

static void grown(uint8_t *map, int32_t n, int32_t grow, int32_t jit)   /* where each column (row) of a grown picture was */
{
    int32_t i, s;
    for (i = 0; i < n; i++) {
        s = i - n / 2;
        s = i - ((s * grow + (s < 0 ? -jit : jit)) / 65536);   /* (towards the middle, as many pixels as it has grown) */
        map[i] = (uint8_t)(s < 0 ? 0 : s >= n ? n - 1 : s);
    }
}

void lg_smear(uint8_t *px, const uint8_t *old, uint32_t keep, uint32_t grow, uint32_t jit, uint8_t *tmp)
{
    uint8_t *col = tmp, *row = tmp + FB_W;
    uint32_t x, y;
    grown(col, (int32_t)FB_W, (int32_t)grow, (int32_t)jit);
    grown(row, (int32_t)FB_H, (int32_t)grow, (int32_t)jit);
    for (y = 0; y < FB_H; y++) {
        const uint8_t *o = old + row[y] * FB_W, *p = o + FB_N;
        uint8_t *q = px + y * FB_W, *c = q + FB_N;
        for (x = 0; x < FB_W; x += 2u) {     /* two pixels and their colour: that of the brighter two */
            uint32_t a = q[x], b = q[x + 1u], s = col[x], d = o[s] * keep >> 8, e = o[col[x + 1u]] * keep >> 8;
            if (d + e > a + b) {
                s &= ~1u;
                c[x] = fade(p[s], keep);
                c[x + 1u] = fade(p[s | 1u], keep);
            }
            q[x] = (uint8_t)(d > a ? d : a);
            q[x + 1u] = (uint8_t)(e > b ? e : b);
        }
    }
}
