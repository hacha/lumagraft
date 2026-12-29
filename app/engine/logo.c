/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The start's wordmark (logo.h). A row: where the letters' edges cross it, once for every copy of the word in the frame:
 * the outlines' as spans, the largest first; the word's own as how much of each pixel is letter; the light on top. */
#include "logo.h"
#include "lg.h"
#include "fastmath.h"
#include "logo_shape.h"

#define W 240
#define UX 0.838671f                 /* along the cut: up to the right, 33 degrees */
#define UY (-0.544639f)
#define HEAL0 11.0f                  /* the picture goes over from .. to */
#define HEAL1 20.0f

#define PX(r, g, b) ((uint32_t)(r) << 20 | (uint32_t)(g) << 10 | (uint32_t)(b))
#define PX_R(p) ((int32_t)((p) >> 20))
#define PX_G(p) ((int32_t)((p) >> 10 & 1023u))
#define PX_B(p) ((int32_t)((p) & 1023u))

typedef struct {                     /* where a copy of the word is: z times as big about (cx, cy), then moved */
    float z, iz, cy, dy, ox;
} place_t;
typedef struct {
    place_t at;
    int32_t c[3];                    /* its line's colour, 0..255 */
    uint32_t c1;                     /* (the same in a word) */
} ring_t;
typedef struct {
    uint32_t px[W];                  /* the row so far, a pixel a word: r, g, b in 10 bits each, 0..255 and over */
    int16_t d[W + 2];                /* the letters' edges, as steps */
    int16_t cov[2][W];
    int16_t own[LOGO_PIC + 1u][3];   /* the letters' picture's row, r g b */
    uint8_t live[W][3];              /* the first screen's */
} work_t;
_Static_assert(2u * sizeof(work_t) <= LOGO_WORK, "LOGO_WORK");

static struct {
    logo_src_t s;
    enum { M_LINE, M_HALVES, M_ONE, M_INTO } mode;
    place_t up, lo;                  /* the halves; from M_ONE on: up, the word */
    float gap;                       /* half the cut's width */
    float lit;                       /* how far from the cut the picture has gone (< 0: not yet) */
    ring_t ring[8];                  /* the outlines, the largest first */
    uint32_t nring;
    ring_t near[3];                  /* M_INTO: the word's own, just behind it */
    float line_w, line_len, line_a;  /* the line of light */
    float glow, glow_k;              /* the light round it at the cut; its fall (the log of what is left a pixel on) */
    int32_t flash;                   /* the letters lighter, 0..255 */
    int32_t into;                    /* M_INTO: the first screen in them, 0..256 */
} F;

static float clamp01(float x) { return fm_clampf(x, 0.0f, 1.0f); }
static float smooth(float a, float b, float x)
{
    x = clamp01((x - a) / (b - a));
    return x * x * (3.0f - 2.0f * x);
}
static float table(const float *v, uint32_t n, float x)   /* between its entries; its last from there on */
{
    uint32_t i = (uint32_t)x;
    return i + 1u >= n ? v[n - 1u] : v[i] + (v[i + 1u] - v[i]) * (x - (float)i);
}

static place_t place(float z, float cx, float cy, float dx, float dy)
{
    place_t p;
    p.z = z * (1.0f / 64.0f);
    p.iz = 1.0f / z;
    p.cy = cy;
    p.dy = dy;
    p.ox = cx + dx - cx * z;
    return p;
}

static void hue(float u, float a, ring_t *r)   /* the outlines' colours in turn: gold, amber, dark, blue */
{
    static const uint8_t PAL[8][3] = {{255, 242, 191}, {255, 199, 89}, {250, 128, 31}, {191, 66, 20},
                                      {89, 31, 41}, {26, 41, 115}, {26, 97, 204}, {89, 184, 255}};
    uint32_t i = (uint32_t)u, k;
    float f = u - (float)i;
    for (k = 0; k < 3u; k++) {
        float p = (float)PAL[i & 7u][k], q = (float)PAL[(i + 1u) & 7u][k];
        r->c[k] = (int32_t)((p + (q - p) * f) * a);
    }
    r->c1 = PX(r->c[0], r->c[1], r->c[2]);
}

static void rings(float t, float a)          /* thrown out since t ago, one after another */
{
    uint32_t j;
    F.nring = 0;
    for (j = 0; j < 8u; j++) {
        float age = t - (float)j * 1.35f, z = 1.0f + 0.035f * age + 0.0065f * age * age;
        float amp = fm_minf(1.0f, 1.15f - age * (1.0f / 19.0f)) * a;
        ring_t *r = &F.ring[F.nring];
        if (age <= 0.0f || z > 3.2f || amp <= 0.0f)
            continue;
        r->at = place(z, 120.0f, 120.0f, 0.0f, 0.0f);
        hue((float)j * 0.95f + 0.6f, amp, r);
        F.nring++;
    }
}

void logo_frame(float t, const logo_src_t *src)
{
    static const float APART[] = {150.0f, 88.0f, 46.0f, 19.0f, 5.0f, 0.0f};
    static const float SHX[] = {0.0f, 2.0f, -2.0f, 1.0f, 0.0f, 0.0f}, SHY[] = {0.0f, -2.0f, 1.0f, 1.0f, -1.0f, 0.0f};
    float u = t - LOGO_HIT, z, o;
    uint32_t h;
    F.s = *src;
    F.nring = 0;
    F.glow = 0.0f;
    F.flash = 0;
    F.lit = -1.0f;
    F.line_a = 1.0f;
    if (t < 0.0f) {
        F.mode = M_LINE;
        F.line_w = 0.7f;
        F.line_len = 46.0f;
        return;
    }
    if (u < 0.0f) {                          /* together, along the cut */
        o = 5.0f + table(APART, 6, t);
        F.mode = M_HALVES;
        F.up = place(1.12f, 120.0f, 120.0f, -UX * o, -UY * o);
        F.lo = place(1.12f, 120.0f, 120.0f, UX * o, UY * o);
        F.gap = 1.6f;
        F.line_w = 1.0f + 0.15f * t;
        F.line_len = 70.0f + 36.0f * t;
        return;
    }
    z = 1.0f + 0.12f * fm_expf(u * -0.625f) + 0.0012f * u;   /* (they land large, and settle) */
    if (t < LOGO_GO) {
        float heal = smooth(HEAL0, HEAL1, t), f = fm_expf(u * (-1.0f / 2.2f)), sx = table(SHX, 6, u), sy = table(SHY, 6, u);
        o = 4.0f * (1.0f - heal);
        F.gap = 1.1f * (1.0f - heal);
        F.up = place(z, 120.0f, 120.0f, sx - UX * o, sy - UY * o);
        F.lo = place(z, 120.0f, 120.0f, sx + UX * o, sy + UY * o);
        F.mode = t > HEAL1 + 1.0f ? M_ONE : M_HALVES;
        if (t >= HEAL0)
            F.lit = (t - HEAL0) * 13.0f;
        rings(u + 1.0f, 1.0f);
        F.glow = f > 0.01f ? 1.1f * f : 0.0f;
        F.glow_k = UY / (10.0f + 5.0f * u);
        F.flash = (int32_t)(127.0f * f);
        F.line_w = 0.7f;
        F.line_len = 150.0f;
        F.line_a = 0.9f * (1.0f - heal);
        return;
    }
    {                                        /* into the M */
        float k = t - LOGO_GO, q = fm_minf(1.0f, (k + 1.0f) / (LOGO_END - LOGO_GO));
        F.mode = M_INTO;
        F.line_a = 0.0f;
        z = (1.0f + 0.0012f * (LOGO_GO - LOGO_HIT)) * fm_expf(3.5f * fm_powf(q, 2.1f));
        F.up = place(z, LOGO_MX, LOGO_MY, 0.0f, 0.0f);
        if (k < 5.0f)
            rings(u + 1.0f, 1.0f - k * 0.2f);
        for (h = 0; h < 3u; h++) {
            float n = 3.0f - (float)h;       /* the furthest behind first */
            F.near[h].at = place(z * fm_expf(-0.10f * n * (0.3f + 2.0f * q)), LOGO_MX, LOGO_MY, 0.0f, 0.0f);
            hue(n * 1.3f + 1.0f, (0.8f - 0.2f * n) * fm_minf(1.0f, k * (1.0f / 3.0f)), &F.near[h]);
        }
        F.into = (int32_t)(256.0f * smooth(0.35f, 0.85f, q));
    }
}

/* the word's edges (in: 1 px in from them) at one height of the screen: the x of each, in and out of the letters by
 * turns, 0 .. W. -> how many (0: nothing of the word there); same: its slab holds the heights h to either side too */
#define CROSS 24u
static uint32_t cross(uint32_t in, const place_t *p, float y, float h, float *x, int *same)
{
    float v = 64.0f * (p->cy + (y - p->cy - p->dy) * p->iz), f;
    uint32_t w, i, k, n;
    h *= 64.0f * p->iz;
    *same = 1;
    for (w = 2u * in; w < 2u * in + 2u; w++) {
        float top = (float)LOGO_SLAB[LOGO_FIRST[w]].y0, end = (float)LOGO_SLAB[LOGO_FIRST[w + 1u] - 1u].y1;
        if (v < top || v >= end) {
            if (v + h > top && v - h < end)
                *same = 0;
            continue;
        }
        for (i = LOGO_FIRST[w]; v >= (float)LOGO_SLAB[i].y1; i++)
            ;
        *same = v - h >= (float)LOGO_SLAB[i].y0 && v + h <= (float)LOGO_SLAB[i].y1;
        f = (v - (float)LOGO_SLAB[i].y0) / (float)(LOGO_SLAB[i].y1 - LOGO_SLAB[i].y0);
        n = LOGO_SLAB[i].n;
        for (k = 0; k < n; k++) {
            const int16_t *e = LOGO_X[LOGO_SLAB[i].at + k];
            x[k] = fm_clampf(((float)e[0] + (float)(e[1] - e[0]) * f) * p->z + p->ox, 0.0f, (float)W);
        }
        return n;
    }
    return 0;
}

static int cover(const place_t *p, uint32_t y, work_t *w, int16_t *cov)   /* how much of each pixel is letter, 0..256:
                                              * once down the row, four times where a corner is in it. -> 0: none */
{
    float e[CROSS];
    int16_t *d = w->d;
    int32_t x, c = 0, h = 256;
    uint32_t s, k, n, any;
    int same;
    any = n = cross(0, p, (float)y + 0.5f, 0.5f, e, &same);
    if (!n && same)
        return 0;
    for (x = 0; x < W + 2; x++)
        d[x] = 0;
    for (s = 0; s < 4u; s++) {
        if (!same) {
            h = 64;
            any |= n = cross(0, p, (float)y + 0.125f + 0.25f * (float)s, 0.0f, e, &(int){0});
        }
        for (k = 0; k < n; k++) {
            int32_t a = (int32_t)e[k], b = (int32_t)((e[k] - (float)a) * (float)h + 0.5f);   /* (before the edge) */
            if (k & 1u)
                b = b - h, d[a] = (int16_t)(d[a] + b), d[a + 1] = (int16_t)(d[a + 1] - h - b);
            else
                d[a] = (int16_t)(d[a] + h - b), d[a + 1] = (int16_t)(d[a + 1] + b);
        }
        if (same)
            break;
    }
    if (!any)
        return 0;
    for (x = 0; x < W; x++)
        cov[x] = (int16_t)(c += d[x]);
    return 1;
}

static inline void over(work_t *w, int32_t x, int32_t m, int32_t r, int32_t g, int32_t b)   /* m of 256 is this */
{
    uint32_t p = w->px[x];
    int32_t n = 256 - m;
    w->px[x] = m >= 256 ? PX(r, g, b)
                        : PX((PX_R(p) * n + r * m) >> 8, (PX_G(p) * n + g * m) >> 8, (PX_B(p) * n + b * m) >> 8);
}

static void dark_span(work_t *w, float a, float b)
{
    int32_t i = (int32_t)a, j = (int32_t)b, k;
    if (i == j) {
        if (i < W)
            over(w, i, (int32_t)((b - a) * 256.0f), 0, 0, 0);
        return;
    }
    over(w, i, (int32_t)(((float)(i + 1) - a) * 256.0f), 0, 0, 0);
    for (k = i + 1; k < j; k++)
        w->px[k] = 0;
    if (j < W)
        over(w, j, (int32_t)((b - (float)j) * 256.0f), 0, 0, 0);
}

static inline void light(work_t *w, int32_t x, int32_t m, const ring_t *c, int max)
{
    uint32_t p = w->px[x];
    int32_t r = c->c[0] * m >> 8, g = c->c[1] * m >> 8, b = c->c[2] * m >> 8;
    if (max)
        w->px[x] = PX(r > PX_R(p) ? r : PX_R(p), g > PX_G(p) ? g : PX_G(p), b > PX_B(p) ? b : PX_B(p));
    else
        w->px[x] = p + PX(r, g, b);
}

static void light_span(work_t *w, float a, float b, const ring_t *c, int max)   /* max: only where it is lighter */
{
    int32_t i = (int32_t)a, j = (int32_t)b, k;
    if (b <= a || i >= W)
        return;
    if (i == j) {
        light(w, i, (int32_t)((b - a) * 256.0f), c, max);
        return;
    }
    light(w, i, (int32_t)(((float)(i + 1) - a) * 256.0f), c, max);
    if (max)
        for (k = i + 1; k < j; k++)
            light(w, k, 256, c, 1);
    else
        for (k = i + 1; k < j; k++)
            w->px[k] += c->c1;
    if (j < W)
        light(w, j, (int32_t)((b - (float)j) * 256.0f), c, max);
}

static void ring_row(const ring_t *r, uint32_t y, work_t *w, int max)   /* what is between the edges and those 1 px in;
                                              * its letters hide what is behind them (max: nothing) */
{
    float o[CROSS], in[CROSS];
    int same;
    uint32_t n = cross(0, &r->at, (float)y + 0.5f, 0.0f, o, &same), m, i, k = 0;
    if (!n)
        return;
    m = cross(1, &r->at, (float)y + 0.5f, 0.0f, in, &same);
    for (i = 0; i + 1u < n; i += 2u) {
        float a = o[i], b = o[i + 1u];
        if (b <= a) {
            while (k + 1u < m && in[k + 1u] <= b)
                k += 2u;
            continue;
        }
        if (!max)
            dark_span(w, a, b);
        for (; k + 1u < m && in[k] < b; k += 2u) {
            light_span(w, a, in[k], r, max);
            a = in[k + 1u];
        }
        light_span(w, a, b, r, max);
    }
}

/* ---------------------------------------------------------------- pictures --- */
typedef struct { int32_t r, g, b; } rgb_t;

static inline int32_t byte(int32_t v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static inline rgb_t rgb(int32_t y, int32_t cb, int32_t cr)
{
    rgb_t c;
    c.r = byte(y + (359 * cr >> 8));
    c.g = byte(y - ((88 * cb + 183 * cr) >> 8));
    c.b = byte(y + (454 * cb >> 8));
    return c;
}

static void own_row(uint32_t y, work_t *w)   /* the letters' picture at row y: 240 of its 90 */
{
    int32_t v = (int32_t)(2u * y + 1u) * 48 - 128, i, f, g;   /* (1/256 of its rows) */
    const uint8_t *a, *b, *c, *d;
    v = v < 0 ? 0 : v > (int32_t)(LOGO_PIC - 1u) * 256 - 1 ? (int32_t)(LOGO_PIC - 1u) * 256 - 1 : v;
    f = v & 255;
    g = 256 - f;
    a = F.s.y + (uint32_t)(v >> 8) * LOGO_PIC;
    b = a + LOGO_PIC;
    c = F.s.c + (uint32_t)(v >> 8) * LOGO_PIC;
    d = c + LOGO_PIC;
    for (i = 0; i < (int32_t)LOGO_PIC; i++) {   /* (a little more of it than it is: on black) */
        int32_t p = i & ~1, q = i & 1 && i + 2 < (int32_t)LOGO_PIC ? p + 2 : p;   /* (between two pairs: both) */
        rgb_t o = rgb(((a[i] * g + b[i] * f) * 294 >> 16) + 15,
                      (((c[p] + c[q]) * g + (d[p] + d[q]) * f) * 147 >> 16) - 147,
                      (((c[p + 1] + c[q + 1]) * g + (d[p + 1] + d[q + 1]) * f) * 147 >> 16) - 147);
        w->own[i][0] = (int16_t)o.r;
        w->own[i][1] = (int16_t)o.g;
        w->own[i][2] = (int16_t)o.b;
    }
    for (i = 0; i < 3; i++)
        w->own[LOGO_PIC][i] = w->own[LOGO_PIC - 1u][i];
}

static inline rgb_t own(const work_t *w, int32_t x)
{
    int32_t u = x ? (2 * x + 1) * 48 - 128 : 0, f = u & 255;
    const int16_t *p = w->own[u >> 8], *q = p + 3;
    rgb_t c;
    c.r = p[0] + ((q[0] - p[0]) * f >> 8);
    c.g = p[1] + ((q[1] - p[1]) * f >> 8);
    c.b = p[2] + ((q[2] - p[2]) * f >> 8);
    return c;
}

static void live_row(uint32_t y, work_t *w)  /* the first screen's row, the very pixels app.c's bands will have */
{
    uint8_t *o = w->live[0];
    uint32_t x;
    if (y < LOGO_LIVE_H) {
        const uint8_t *p = F.s.live + (y / 3u * 2u + (y % 3u == 2u)) * FB_W, *k = p + FB_N;
        for (x = 0; x < FB_W; x += 2u, o += 9) {
            int32_t d = (int32_t)F.s.dim, cb = ((int32_t)k[x] - 128) * d, cr = ((int32_t)k[x + 1u] - 128) * d;
            rgb_t c;
            cb = (cb + (cb >> 31 & 255)) >> 8;   /* (as out.c has it) */
            cr = (cr + (cr >> 31 & 255)) >> 8;
            c = rgb(p[x] * d >> 8, cb, cr);
            o[0] = o[3] = (uint8_t)c.r;
            o[1] = o[4] = (uint8_t)c.g;
            o[2] = o[5] = (uint8_t)c.b;
            c = rgb(p[x + 1u] * d >> 8, cb, cr);
            o[6] = (uint8_t)c.r;
            o[7] = (uint8_t)c.g;
            o[8] = (uint8_t)c.b;
        }
        return;
    }
    for (x = 0; x < W; x++, o += 3) {
        uint32_t v = F.s.panel ? F.s.panel[(y - LOGO_LIVE_H) * W + x] : 0u;
        o[0] = (uint8_t)(v & 0xF8u);         /* (its bytes swapped) */
        o[1] = (uint8_t)(v << 5 | (v >> 11 & 0x1Cu));
        o[2] = (uint8_t)(v >> 5 & 0xF8u);
    }
}

/* -------------------------------------------------------------------- rows --- */
static void light_row(uint32_t y, work_t *w)   /* the cut's line, the light round it */
{
    float fy = (float)y - 119.5f, x0 = 119.5f + fy * (UX / UY);   /* (where the cut crosses the row) */
    int32_t x, a, b;
    if (F.line_a > 0.0f) {
        float r = 2.5f * F.line_w * (-1.0f / UY);
        a = (int32_t)fm_clampf(x0 - r, 0.0f, (float)W);
        b = (int32_t)fm_clampf(x0 + r + 1.0f, 0.0f, (float)W);
        for (x = a; x < b; x++) {
            float fx = (float)x - 119.5f, d = (fy * UX - fx * UY) / F.line_w, l = fx * UX + fy * UY;
            float v = 255.0f * F.line_a * fm_expf(-d * d) * clamp01((F.line_len - fm_fabsf(l)) * (1.0f / 12.0f));
            w->px[x] += PX(v, v * 0.86f, v * 0.60f);
        }
    }
    if (F.glow > 0.0f) {
        float on = fm_expf(F.glow_k);
        int32_t dir;
        for (dir = -1; dir <= 1; dir += 2) { /* a pixel further along the row, that much less */
            float v;
            x = (int32_t)fm_clampf(x0, 0.0f, (float)W - 1.0f) + (dir > 0);
            v = 255.0f * F.glow * fm_expf(fm_fabsf((float)x - x0) * F.glow_k);
            for (; x >= 0 && x < W && v >= 1.0f; x += dir, v *= on)
                w->px[x] += PX(v, v * 0.72f, v * 0.27f);
        }
    }
}

static void pic_span(work_t *w, const int16_t *cov, int32_t a, int32_t b, int32_t add)   /* letters of the picture */
{
    int32_t x;
    for (x = a; x < b; x++) {
        int32_t m = cov[x];
        if (m > 0) {
            rgb_t v = own(w, x);
            over(w, x, m, v.r + add, v.g + add, v.b + add);
        }
    }
}

static int32_t column(float x) { return (int32_t)fm_clampf(x, 0.0f, (float)W); }

/* columns a .. b - 1, whatever is in them: white, the picture, the cut between the halves (up, lo: there is some of
 * them), the picture come over from it, a warm edge first; at: column 0's distance from the cut */
static void cut_span(work_t *w, int32_t a, int32_t b, float at, int up, int lo)
{
    int32_t x, add = F.flash;
    for (x = a; x < b; x++) {
        float d = at - (float)x * UY;
        int32_t p = up ? w->cov[0][x] : 0, q = lo ? w->cov[1][x] : 0, m;
        rgb_t v, c;
        if (!(p | q))
            continue;
        p = (int32_t)((float)p * clamp01(0.5f - d - F.gap));
        q = (int32_t)((float)q * clamp01(0.5f + d - F.gap));
        m = p + q;
        if (m <= 0)
            continue;
        v = own(w, x);
        c.r = c.g = c.b = 255;
        if (F.lit >= 0.0f) {
            float e = F.lit + d;
            int32_t l = (int32_t)(256.0f * clamp01(e * 0.1f));
            int32_t s = e < 18.0f ? (int32_t)(255.0f * fm_expf(e * e * (-1.0f / 49.0f))) : 0;
            c.r = (255 * (256 - l) + byte(v.r + s) * l) >> 8;
            c.g = (255 * (256 - l) + byte(v.g + (s * 184 >> 8)) * l) >> 8;
            c.b = (255 * (256 - l) + byte(v.b + (s * 69 >> 8)) * l) >> 8;
        }
        if (q) {
            q = q * 256 / m;
            c.r += (v.r - c.r) * q >> 8;
            c.g += (v.g - c.g) * q >> 8;
            c.b += (v.b - c.b) * q >> 8;
        }
        over(w, x, m, c.r + add, c.g + add, c.b + add);
    }
}

static void halves_row(uint32_t y, work_t *w)
{
    int up = cover(&F.up, y, w, w->cov[0]), lo = cover(&F.lo, y, w, w->cov[1]);
    float at = ((float)y - 119.5f) * UX + 119.5f * UY;   /* (the white half's side < 0) */
    float x0 = at * (1.0f / UY), k = -1.0f / UY;   /* the column on the cut; columns to a unit away from it */
    int32_t c0 = column(x0 - (F.gap + 0.5f) * k), c1 = column(x0 + (F.gap + 0.5f) * k + 1.0f), x, add = F.flash;
    int32_t w1 = c0, l1 = c0;                /* white up to w1, the edge up to l1, the picture up to c0, the cut up to c1 */
    if (!up && !lo)
        return;
    own_row(y, w);
    if (up && F.lit >= 0.0f) {
        w1 = column(x0 - F.lit * k);
        l1 = column(x0 - (F.lit - 18.0f) * k);
        w1 = w1 > c0 ? c0 : w1;
        l1 = l1 > c0 ? c0 : l1;
    }
    if (up) {
        for (x = 0; x < w1; x++)
            if (w->cov[0][x] > 0)
                over(w, x, w->cov[0][x], 255 + add, 255 + add, 255 + add);
        cut_span(w, w1, l1, at, up, 0);
        pic_span(w, w->cov[0], l1, c0, add);
    }
    cut_span(w, c0, c1, at, up, lo);
    if (lo)
        pic_span(w, w->cov[1], c1, W, add);
}

static void one_row(uint32_t y, work_t *w)
{
    if (!cover(&F.up, y, w, w->cov[0]))
        return;
    own_row(y, w);
    pic_span(w, w->cov[0], 0, W, 0);
}

static void into_row(uint32_t y, work_t *w)
{
    int32_t x, p = F.into;
    if (!cover(&F.up, y, w, w->cov[0]))
        return;
    if (p < 256)
        own_row(y, w);
    if (p > 0)
        live_row(y, w);
    if (!p) {
        pic_span(w, w->cov[0], 0, W, 0);
        return;
    }
    for (x = 0; x < W; x++) {
        int32_t m = w->cov[0][x];
        const uint8_t *s = w->live[x];
        rgb_t v = {s[0], s[1], s[2]}, o;
        if (m <= 0)
            continue;
        if (p < 256) {
            o = own(w, x);
            v.r = o.r + ((v.r - o.r) * p >> 8);
            v.g = o.g + ((v.g - o.g) * p >> 8);
            v.b = o.b + ((v.b - o.b) * p >> 8);
        }
        over(w, x, m, v.r, v.g, v.b);
    }
}

void logo_rows(uint32_t y0, uint32_t n, uint32_t from, uint32_t step, uint16_t *out, uint32_t part)
{
    work_t *w = (work_t *)F.s.work + (part & 1u);
    uint32_t r, x, i;
    for (r = from; r < n; r += step) {
        uint32_t y = y0 + r;
        uint16_t *o = out + r * (uint32_t)W;
        for (x = 0; x < (uint32_t)W; x++)
            w->px[x] = 0;
        for (i = 0; i < F.nring; i++)
            ring_row(&F.ring[i], y, w, 0);
        if (F.mode == M_HALVES)
            halves_row(y, w);
        else if (F.mode == M_ONE)
            one_row(y, w);
        else if (F.mode == M_INTO) {
            for (i = 0; i < 3u; i++)
                ring_row(&F.near[i], y, w, 1);
            into_row(y, w);
        }
        light_row(y, w);
        for (x = 0; x < (uint32_t)W; x++) {
            uint32_t p = w->px[x], v = 0;
            if (p) {
                int32_t a = PX_R(p), b = PX_G(p), c = PX_B(p);
                a = a > 255 ? 255 : a;
                b = b > 255 ? 255 : b;
                c = c > 255 ? 255 : c;
                v = (uint32_t)(a >> 3 << 11 | b >> 2 << 5 | c >> 3);
            }
            o[x] = (uint16_t)(v >> 8 | v << 8);
        }
    }
}
