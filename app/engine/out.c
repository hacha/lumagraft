/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The effects of what goes out (lg.h): a picture's rows as they are read for the screen or for the JPEG, never the
 * picture itself: a chain that reads its own last frame has nothing of them in it. */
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

void lg_out_set(lg_out_t *o, const lg_fx_t *f)
{
    uint32_t y, i, h;
    o->on = f->on;
    if (!f->on)
        return;
    o->dim = f->dim;
    o->white = f->white;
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

static void round_by(uint8_t *to, const uint8_t *s, uint32_t t)   /* a row moved t to the left, round */
{
    uint32_t x;
    for (x = 0; x < FB_W - t; x++)
        to[x] = s[x + t];
    for (; x < FB_W; x++)
        to[x] = s[x + t - FB_W];
}

void lg_out_rows(const lg_out_t *o, const uint8_t *px, uint32_t y, uint32_t n, uint8_t *to)
{
    uint32_t r, x, k = o->dim;
    for (r = 0; r < n; r++) {
        const uint8_t *s = px + (y + r) * FB_W, *c = s + FB_N;
        uint8_t *a = to + r * FB_W, *b = a + n * FB_W;
        if (o->white || !k) {
            for (x = 0; x < FB_W; x++) {
                a[x] = (uint8_t)(o->white ? 255u * k >> 8 : 0u);
                b[x] = 128u;
            }
            continue;
        }
        if (o->tear[y + r] | o->ctear[y + r]) {
            round_by(a, s, o->tear[y + r]);
            round_by(b, c, o->ctear[y + r]);   /* (even: a Cb and its Cr stay together) */
            if (k == 256u)
                continue;
            s = a;
            c = b;
        }
        for (x = 0; x < FB_W; x++) {
            a[x] = (uint8_t)(s[x] * k >> 8);
            b[x] = fade(c[x], k);
        }
    }
}
