/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The picture as a JPEG (lg.h): the tables and the headers are Synthesthetic's encoder's (vjpeg.c), a row of MCUs is
 * coded here, bit for bit as its vjpeg_row2 did, for the one kind of picture there is: every pixel doubled both ways, a
 * colour for each two pixels across. Of a brightness block's 8 x 8 only 4 x 4 are numbers of their own (its transform has
 * nothing in the fifth row and column), of a colour block's 4 x 8; what is quantised to nothing is only compared, and the
 * bits go out from registers. Its own unit, at -O2; what a row works in is on the stack (~700 B) */
#include <stdint.h>
#include "lg.h"
#define VJ_HEAD_ONLY
#include "vjpeg.c"

typedef struct { uint16_t recip, small; uint8_t k; } quant_t;   /* a coefficient's 65536 / (8 q); the most that is
                                              * quantised to 0; its place in the zigzag */
typedef struct {
    quant_t q[8][8];                         /* by column, then row */
    int32_t none[8];                         /* a column whose numbers are all in -none .. none - 1 before its transform
                                              * is quantised to nothing (0: never known) */
} table_t;
static vjpeg_t enc;                          /* the headers, the quantisation tables */
static table_t tab[2];                       /* brightness, colour */
static const uint8_t *jpx;
static const lg_out_t *jout;

static void table_set(uint32_t t)
{
    /* the most a column's transform makes of numbers up to 1, x 1024, rounded up: the sum of its cosines' sizes x
     * sqrt(1/8); of pairs, less from the fourth on */
    static const uint16_t MOST[2][8] = {{2048, 1857, 1893, 1574, 0, 1052, 785, 370},
                                        {2048, 1857, 1893, 1857, 2048, 1857, 1893, 1857}};
    uint32_t x, y;
    for (x = 0; x < 8u; x++) {
        uint32_t lim = 4096u;
        for (y = 0; y < 8u; y++) {
            quant_t *q = &tab[t].q[x][y];
            uint32_t r = enc.recip[t][y * 8u + x];
            q->recip = (uint16_t)r;
            q->small = (uint16_t)(0x7FFFu / r);   /* (a * r + 0x8000 < 0x10000) */
            q->k = VJ_ZIGZAG[y * 8u + x];
            while (lim && (MOST[t][y] * lim >> 10) + 2u > q->small)
                lim >>= 1;
        }
        tab[t].none[x] = x ? (int32_t)lim : 0;   /* (the first has the DC) */
    }
}

int32_t lg_jpeg_head(const uint8_t *px, const lg_out_t *o, uint32_t quality, uint8_t *out, uint32_t cap)
{
    vjpeg_src_t src = {0};
    int32_t n;
    src.w = FB_W;
    src.h = FB_H;
    jpx = px;
    jout = o;
    n = vjpeg_head(&enc, &src, quality, out, cap);
    table_set(0);
    table_set(1);
    return n;
}

typedef struct { uint8_t *p, *end; uint32_t buf, nb, over; } bw_t;   /* nb: 0..7 bits still to go, the lowest of buf */
VJ_INLINE void bw(bw_t *w, uint32_t bits, uint32_t len, int room)   /* len 1..25, nothing above them in bits */
{
    uint32_t nb = w->nb + len, buf = w->buf << len | bits;
    while (nb >= 8u) {
        uint32_t b;
        nb -= 8u;
        b = buf >> nb & 0xFFu;
        if (room || w->p < w->end)
            *w->p++ = (uint8_t)b;
        else
            w->over = 1;
        if (b == 0xFFu) {                    /* byte stuffing */
            if (room || w->p < w->end)
                *w->p++ = 0;
            else
                w->over = 1;
        }
    }
    w->buf = buf;
    w->nb = nb;
}
#define BLOCK_MOST 440u                      /* bytes: 64 codes of 26 bits, all stuffed */

VJ_INLINE void put_coef(bw_t *w, uint32_t t, uint32_t a, uint32_t neg, uint32_t n, int room)   /* a code, then a's n
                                              * bits (all turned round below 0); neg: 0 or ~0 */
{
    uint32_t len = t >> 16, v = (a ^ neg) & ((1u << n) - 1u);
    t &= 0xFFFFu;
    if (len + n > 25u) {
        bw(w, t, len, room);
        bw(w, v, n, room);
    } else {
        bw(w, t << n | v, len + n, room);
    }
}
#define NBITS(a) (32u - (uint32_t)__builtin_clz(a))

typedef struct { uint32_t some[2]; int32_t dc; int16_t c[64]; } coef_t;   /* a block quantised, in the zigzag's order; some:
                                              * which are not 0, the first the highest bit (c has only those; dc its own) */

VJ_INLINE void put_dc(bw_t *w, int32_t q, int32_t *last, const uint32_t *codes, int room)
{
    int32_t d = q - *last;
    uint32_t neg = (uint32_t)(d >> 31), a = ((uint32_t)d ^ neg) - neg;
    *last = q;
    if (d)
        put_coef(w, codes[NBITS(a)], a, neg, NBITS(a), room);
    else
        bw(w, codes[0] & 0xFFFFu, codes[0] >> 16, room);
}

VJ_INLINE void block(bw_t *w, const coef_t *q, int32_t *last, const uint32_t *dc, const uint32_t *ac, int room)
{
    uint32_t h, k = 0;
    put_dc(w, q->dc, last, dc, room);
    for (h = 0; h < 2u; h++) {
        uint32_t m = q->some[h];
        while (m) {
            uint32_t z = (uint32_t)__builtin_clz(m), at = h * 32u + z, run = at - k - 1u, neg, a, n;
            int32_t v = q->c[at];
            m &= ~(0x80000000u >> z);
            k = at;
            neg = (uint32_t)(v >> 31);
            a = ((uint32_t)v ^ neg) - neg;
            n = NBITS(a);
            for (; run > 15u; run -= 16u)
                bw(w, ac[0xF0] & 0xFFFFu, ac[0xF0] >> 16, room);
            put_coef(w, ac[run << 4 | n], a, neg, n, room);
        }
    }
    if (k != 63u)
        bw(w, ac[0] & 0xFFFFu, ac[0] >> 16, room);
}
static __attribute__((noinline)) void put_block(bw_t *to, const coef_t *q, int32_t *last, const uint32_t *dc,
                                                const uint32_t *ac)
{
    bw_t w = *to;
    if ((uint32_t)(w.end - w.p) >= BLOCK_MOST)
        block(&w, q, last, dc, ac, 1);
    else
        block(&w, q, last, dc, ac, 0);
    *to = w;
}

VJ_INLINE int32_t quantised(int32_t v, uint32_t recip)
{
    uint32_t neg = (uint32_t)(v >> 31), a = ((((uint32_t)v ^ neg) - neg) * recip + 0x8000u) >> 16;
    return (int32_t)((a ^ neg) - neg);
}
VJ_INLINE void keep(coef_t *q, const quant_t *t, int32_t v)   /* if it is not quantised to 0 */
{
    uint32_t small = t->small;
    if ((uint32_t)v + small > 2u * small) {
        q->c[t->k] = (int16_t)quantised(v, t->recip);
        q->some[t->k >> 5] |= 0x80000000u >> (t->k & 31u);
    }
}
VJ_INLINE void flat(coef_t *q, uint32_t v, const table_t *t)   /* a block all of one value */
{
    q->dc = quantised(((int32_t)v - 128) * 64, t->q[0][0].recip);
}

/* four numbers, each twice: their transform (vj_fdct2's sums), without the fifth, which is 0. The first is not rounded:
 * sum of the four is left to the caller */
#define PAIRS(a, b, c, e, SH, r0, o1, o2, o3, o5, o6, o7) do { \
        int32_t p_ = (a) + (e), q_ = (b) + (c), t_ = p_ - q_, x_ = (a) - (e), y_ = (b) - (c), s_ = x_ + y_; \
        r0 = p_ + q_; \
        o2 = VJ_DESCALE(t_ * VJ_F2_A, SH); \
        o6 = VJ_DESCALE(-t_ * VJ_F2_B, SH); \
        o7 = VJ_DESCALE(y_ * VJ_F_0_298 - s_ * VJ_F2_S7, SH); \
        o5 = VJ_DESCALE(y_ * VJ_F_2_053 - s_ * VJ_F2_S5, SH); \
        o3 = VJ_DESCALE(x_ * VJ_F_3_072 - s_ * VJ_F2_S3, SH); \
        o1 = VJ_DESCALE(x_ * VJ_F_1_501 + s_ * VJ_F2_S1, SH); \
    } while (0)
#define SH1 (VJ_CONST_BITS - VJ_PASS1_BITS)
#define SH2 (VJ_CONST_BITS + VJ_PASS1_BITS)

#define IN(v, n) ((uint32_t)((v) + (n)))     /* (below 2 n: it is in -n .. n - 1; n a power of 2, so several are or-ed) */

static void fdct_y(const uint8_t *const *rows, uint32_t x, coef_t *q)   /* 4 x 4 pixels */
{
    const table_t *t = &tab[0];
    int32_t d[4][8], r0;
    uint32_t i, diff = 0;
    q->some[0] = q->some[1] = 0;
    for (i = 0; i < 4u; i++) {
        const uint8_t *s = rows[i] + x;
        int32_t a = s[0], b = s[1], c = s[2], e = s[3], *o = d[i];
        diff |= (uint32_t)((a ^ b) | (b ^ c) | (c ^ e) | (a ^ rows[0][x]));
        PAIRS(a, b, c, e, SH1, r0, o[1], o[2], o[3], o[5], o[6], o[7]);
        o[0] = (r0 - 512) * (2 << VJ_PASS1_BITS);
    }
    if (!diff) {
        flat(q, rows[0][x], t);
        return;
    }
    for (i = 0; i < 8u; i += 1u + (i == 3u)) {
        const quant_t *k = t->q[i];
        int32_t a = d[0][i], b = d[1][i], c = d[2][i], e = d[3][i], n = t->none[i], o1, o2, o3, o5, o6, o7;
        if ((IN(a, n) | IN(b, n) | IN(c, n) | IN(e, n)) < 2u * (uint32_t)n)
            continue;
        PAIRS(a, b, c, e, SH2, r0, o1, o2, o3, o5, o6, o7);
        r0 = VJ_DESCALE(2 * r0, VJ_PASS1_BITS);
        if (i)
            keep(q, k, r0);
        else
            q->dc = quantised(r0, k->recip);
        keep(q, k + 1, o1);
        keep(q, k + 2, o2);
        keep(q, k + 3, o3);
        keep(q, k + 5, o5);
        keep(q, k + 6, o6);
        keep(q, k + 7, o7);
    }
}

static void fdct_c(const uint8_t *const *rows, uint32_t x, coef_t *q)   /* 4 x 8, every other byte */
{
    const table_t *t = &tab[1];
    int32_t d[8][8], r0;
    uint32_t i, diff = 0;
    q->some[0] = q->some[1] = 0;
    for (i = 0; i < 8u; i++) {
        const uint8_t *s = rows[i] + x;
        int32_t a = s[0], b = s[2], c = s[4], e = s[6], *o = d[i];
        diff |= (uint32_t)((a ^ b) | (b ^ c) | (c ^ e) | (a ^ rows[0][x]));
        PAIRS(a, b, c, e, SH1, r0, o[1], o[2], o[3], o[5], o[6], o[7]);
        o[0] = (r0 - 512) * (2 << VJ_PASS1_BITS);
    }
    if (!diff) {
        flat(q, rows[0][x], t);
        return;
    }
    for (i = 0; i < 8u; i += 1u + (i == 3u)) {   /* vj_fdct's columns */
        const quant_t *k = t->q[i];
        const int32_t *p = &d[0][i];
        int32_t p0 = p[0], p1 = p[8], p2 = p[16], p3 = p[24], p4 = p[32], p5 = p[40], p6 = p[48], p7 = p[56],
                n = t->none[i], t0, t1, t2, t3, t4, t5, t6, t7, a, b, c, e, z1, z2, z3, z4, z5;
        if ((IN(p0, n) | IN(p1, n) | IN(p2, n) | IN(p3, n) | IN(p4, n) | IN(p5, n) | IN(p6, n) | IN(p7, n))
            < 2u * (uint32_t)n)
            continue;
        t0 = p0 + p7; t7 = p0 - p7;
        t1 = p1 + p6; t6 = p1 - p6;
        t2 = p2 + p5; t5 = p2 - p5;
        t3 = p3 + p4; t4 = p3 - p4;
        a = t0 + t3; e = t0 - t3;
        b = t1 + t2; c = t1 - t2;
        r0 = VJ_DESCALE(a + b, VJ_PASS1_BITS);
        if (i)
            keep(q, k, r0);
        else
            q->dc = quantised(r0, k->recip);
        keep(q, k + 4, VJ_DESCALE(a - b, VJ_PASS1_BITS));
        z1 = (c + e) * VJ_F_0_541;
        keep(q, k + 2, VJ_DESCALE(z1 + e * VJ_F_0_765, SH2));
        keep(q, k + 6, VJ_DESCALE(z1 - c * VJ_F_1_847, SH2));
        z1 = t4 + t7; z2 = t5 + t6; z3 = t4 + t6; z4 = t5 + t7;
        z5 = (z3 + z4) * VJ_F_1_175;
        t4 *= VJ_F_0_298; t5 *= VJ_F_2_053; t6 *= VJ_F_3_072; t7 *= VJ_F_1_501;
        z1 *= -VJ_F_0_899; z2 *= -VJ_F_2_562; z3 = z3 * -VJ_F_1_961 + z5; z4 = z4 * -VJ_F_0_390 + z5;
        keep(q, k + 7, VJ_DESCALE(t4 + z1 + z3, SH2));
        keep(q, k + 5, VJ_DESCALE(t5 + z2 + z4, SH2));
        keep(q, k + 3, VJ_DESCALE(t6 + z2 + z3, SH2));
        keep(q, k + 1, VJ_DESCALE(t7 + z1 + z4, SH2));
    }
}

int32_t lg_jpeg_row(uint32_t e, uint32_t row, uint8_t *tmp, uint8_t *out, uint32_t cap)
{
    uint32_t y = row * 8u, n = FB_H - y < 8u ? FB_H - y : 8u, x, i;
    const uint8_t *ry[8], *rc[8], *px = jpx + y * FB_W, *cx = px + FB_N;
    int32_t last[3] = {0, 0, 0};
    coef_t q;
    bw_t w = {out, out + cap, 0, 0, 0};
    (void)e;
    if (jout->on) {                          /* (those rows with the effects on them) */
        lg_out_rows(jout, jpx, y, n, tmp);
        px = tmp;
        cx = tmp + n * FB_W;
    }
    for (i = 0; i < 8u; i++) {               /* (past the lower edge: the last one again) */
        ry[i] = px + (i < n ? i : n - 1u) * FB_W;
        rc[i] = cx + (i < n ? i : n - 1u) * FB_W;
    }
    for (x = 0; x < FB_W; x += 8u) {
        for (i = 0; i < 4u; i++) {
            fdct_y(ry + (i & 2u) * 2u, x + (i & 1u) * 4u, &q);
            put_block(&w, &q, &last[0], VJ_YDC, VJ_YAC);
        }
        for (i = 0; i < 2u; i++) {
            fdct_c(rc, x + i, &q);
            put_block(&w, &q, &last[1u + i], VJ_CDC, VJ_CAC);
        }
        if (w.over)
            return -1;
    }
    if (w.nb)                                /* ones up to a byte */
        bw(&w, (1u << (8u - w.nb)) - 1u, 8u - w.nb, 0);
    return w.over ? -1 : (int32_t)(w.p - out);
}
