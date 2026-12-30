/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* The chain (lg.h): the nodes and their knobs, the list of row operations a frame runs, those operations.
 *
 * lg_prepare reads the chain backwards for its coordinates (the last geometry node acts on the finished picture, so a
 * pixel's coordinates go through these from the last to the first, then to the source) and forwards for its colours.
 * Neighbouring turns, scales and stretches become one matrix, and the first matrix comes with the pixels' own
 * coordinates: a chain of only those costs as much as its source.
 *
 * A source with one number a point (osc, noi, vor, sha) writes that number, and a table of 256 steps turns it into a
 * colour (read between its steps). The color nodes up to the next blend work on the table, not on the pixels. After a
 * blend, on a gradient or on a buffer they work on the pixels. A picture without colour is one channel until something
 * colours it.
 *
 * Rows go in halves (CHUNK pixels) through registers: U, V a point's coordinates (the picture's height is 1, its middle
 * 0, 0, y down), C a colour, its alpha last. Values are floats and pass 0..1 freely, as hydra's do, until the picture is
 * written. No libc here (the device has none), no locals of any size (the second core's stack is small). */
#include <stdint.h>
#include "plat.h"
#include "fastmath.h"
#include "lg.h"

/* ------------------------------------------------------------- the nodes --- */
static const char *const SIDES_N[] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "100"};
/* a knob: name, kind, units in 1, lowest, highest, where it starts (in units), version 2's units, version 1's top (lg.h) */
#define NOP {"", PK_NONE, 1, 0, 0, 0, 1, 0.0f, 0}
#define UNIT(name, def) {name, PK_LIN, 100, 0, 127, def, 100, 1.27f, 0}    /* 0 .. 1.27 */
#define SIGNED(name, def, top) {name, PK_BIP, 100, -(top), top, def, 100, (float)(top) * 0.01f, 0}
#define SPEED(name, def, top, old) {name, PK_BIQ, 100, -(top), top, def, 1000, old, 0}
#define RISING(name, per, def, top, per2, old) {name, PK_SQR, per, 0, top, def, per2, old, 0}
#define RATIO(name, lo, def, top, old) {name, PK_OCT, 100, lo, top, def, 100, old, 0}
#define WHOLE(name, def, top) {name, PK_INT, 1, 1, top, def, 1, 0.0f, 0}

static const lg_def_t SOURCE[] = {
    {"osc", "osc", {RISING("freq", 10, 600, 2400, 10, 236.265f), SPEED("sync", 10, 250, 2.025f),
                    {"offset", PK_LIN, 100, 0, 640, 0, 100, 6.35f, 0}, NOP}},
    {"noise", "noi", {RISING("scale", 10, 100, 600, 20, 59.6487f), RISING("offset", 100, 10, 250, 1000, 2.05727f), NOP, NOP}},
    {"noise1", "noi1", {RISING("scale", 100, 100, 800, 100, 7.965f), {"offset", PK_LIN, 100, 0, 1280, 0, 20, 12.7f, 0}, NOP, NOP}},
    {"voronoi", "vor", {RISING("scale", 10, 50, 400, 20, 35.0023f), RISING("speed", 100, 30, 300, 1000, 2.74303f),
                        UNIT("blending", 30), NOP}},
    {"shape", "sha", {{"sides", PK_ENUM, 1, 0, 11, 1, 1, 0.0f, SIDES_N}, UNIT("radius", 30),
                      RISING("smoothing", 100, 1, 200, 1000, 1.99124f), NOP}},
    {"gradient", "grad", {RISING("speed", 100, 0, 800, 1000, 8.0f), NOP, NOP, NOP}},
    {"solid", "sol", {UNIT("r", 100), UNIT("g", 0), UNIT("b", 0), UNIT("a", 100)}},
    {"o0", "o0", {NOP, NOP, NOP, NOP}},
    {"o1", "o1", {NOP, NOP, NOP, NOP}},
    {"o2", "o2", {NOP, NOP, NOP, NOP}},
    {"o3", "o3", {NOP, NOP, NOP, NOP}},
};
static const lg_def_t GEOMETRY[] = {
    {"rotate", "rot", {SIGNED("angle", 50, 315), SPEED("speed", 0, 400, 4.0f), NOP, NOP}},
    {"scale", "sca", {RATIO("amount", 10, 150, 1000, 3.07105f), RATIO("xMult", 25, 100, 400, 2.0f),
                      RATIO("yMult", 25, 100, 400, 2.0f), NOP}},
    {"pixelate", "pix", {{"pixelX", PK_SQR, 1, 2, 160, 20, 10, 145.368f, 0},
                         {"pixelY", PK_SQR, 1, 2, 160, 20, 10, 145.368f, 0}, NOP, NOP}},
    {"repeat", "rep", {WHOLE("repeatX", 3, 12), WHOLE("repeatY", 3, 12), UNIT("offsetX", 0), UNIT("offsetY", 0)}},
    {"mirrorRepeat", "mrep", {WHOLE("repeatX", 3, 12), WHOLE("repeatY", 3, 12), RATIO("curve", 12, 100, 800, 3.0f),
                              UNIT("offsetX", 0)}},
    {"kaleid", "kaleid", {WHOLE("nSides", 4, 12), UNIT("smoothness", 0), UNIT("amount", 100), NOP}},
    {"scroll", "scr", {SIGNED("scrollX", 0, 126), SIGNED("scrollY", 0, 126), SPEED("speedX", 10, 200, 2.0f),
                       SPEED("speedY", 0, 200, 2.0f)}},
    {"mirror", "mirror", {UNIT("axis", 50), NOP, NOP, NOP}},
};
static const lg_def_t COLOR[] = {
    {"brightness", "bri", {SIGNED("amount", 20, 126), NOP, NOP, NOP}},
    {"contrast", "cont", {RISING("amount", 100, 160, 1300, 100, 12.744f), NOP, NOP, NOP}},
    {"saturate", "sat", {RISING("amount", 100, 200, 1300, 100, 12.9032f), NOP, NOP, NOP}},
    {"hue", "hue", {UNIT("hue", 40), NOP, NOP, NOP}},
    {"color", "col", {SIGNED("r", 100, 252), SIGNED("g", 52, 252), SIGNED("b", 20, 252), SIGNED("a", 100, 252)}},
    {"colorama", "colama", {RISING("amount", 100, 10, 150, 1000, 1.2445f), NOP, NOP, NOP}},
    {"posterize", "pstr", {WHOLE("bins", 3, 16), RATIO("gamma", 20, 60, 500, 2.0187f), NOP, NOP}},
    {"thresh", "thr", {UNIT("threshold", 50), UNIT("tolerance", 4), NOP, NOP}},
    {"invert", "inv", {UNIT("amount", 100), NOP, NOP, NOP}},
    {"luma", "lu", {UNIT("threshold", 50), UNIT("tolerance", 10), NOP, NOP}},
    {"shift", "shift", {UNIT("r", 50), UNIT("g", 0), UNIT("b", 0), NOP}},
};
static const lg_def_t BLEND[] = {
    {"blend", "ble", {UNIT("amount", 50), NOP, NOP, NOP}},
    {"layer", "lay", {UNIT("amount", 100), NOP, NOP, NOP}},
    {"add", "add", {UNIT("amount", 100), NOP, NOP, NOP}},
    {"sub", "sub", {UNIT("amount", 100), NOP, NOP, NOP}},
    {"mult", "mul", {UNIT("amount", 100), NOP, NOP, NOP}},
    {"diff", "diff", {UNIT("amount", 100), NOP, NOP, NOP}},
    {"screen", "screen", {UNIT("amount", 100), NOP, NOP, NOP}},
    {"mask", "mask", {UNIT("amount", 100), NOP, NOP, NOP}},
};
static const lg_def_t MODULATE[] = {
    {"modulate", "mod", {SPEED("amount", 20, 250, 2.025f), NOP, NOP, NOP}},
    {"modulateRotate", "modRot", {SIGNED("multiple", 100, 630), SIGNED("offset", 0, 315), NOP, NOP}},
    {"modulateScale", "modSca", {SIGNED("multiple", 50, 630), SIGNED("offset", 100, 630), NOP, NOP}},
};
static const lg_def_t *const GROUP[GR_N] = {SOURCE, GEOMETRY, COLOR, BLEND, MODULATE};
#define COUNT(a) (sizeof(a) / sizeof(a)[0])
static const uint8_t GROUP_N[GR_N] = {COUNT(SOURCE), COUNT(GEOMETRY), COUNT(COLOR), COUNT(BLEND), COUNT(MODULATE)};
const char *const LG_GROUP_NAME[GR_N] = {"SOURCE", "GEOMETRY", "COLOR", "BLEND", "MODULATE"};

uint32_t lg_group_n(uint32_t group) { return GROUP_N[group]; }
const lg_def_t *lg_def(uint32_t type) { return &GROUP[type >> 4][type & 15u]; }

float lg_place(const lg_param_t *p, float u)
{
    float lo = (float)p->lo, hi = (float)p->hi, t = fm_clampf((u - lo) / (hi - lo), 0.0f, 1.0f), l;
    switch (p->kind) {
    case PK_SQR: return fm_sqrtf(t);
    case PK_BIQ:
        t = 2.0f * t - 1.0f;
        l = 0.5f * fm_sqrtf(fm_fabsf(t));
        return t < 0.0f ? 0.5f - l : 0.5f + l;
    case PK_OCT:
        l = fm_log2f(fm_clampf(u, lo, hi) / lo) / fm_log2f(hi / lo);
        return fm_clampf(l, 0.0f, 1.0f);
    default: return t;
    }
}

int32_t lg_from_v1(const lg_param_t *p, float at)
{
    float lo = lg_value(p, (float)p->lo), v, t = at * (1.0f / 127.0f), m = fm_maxf((at - 64.0f) * (1.0f / 63.0f), -1.0f);
    int32_t u;
    switch (p->kind) {
    case PK_LIN: v = p->old * t; break;
    case PK_SQR: v = lo + (p->old - lo) * t * t; break;
    case PK_BIP: v = p->old * m; break;
    case PK_BIQ: v = p->old * m * fm_fabsf(m); break;
    case PK_OCT: v = fm_exp2f(p->old * m); break;
    default: v = lo + at; break;             /* INT, ENUM */
    }
    v *= (float)p->per;
    u = (int32_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
    return u < p->lo ? p->lo : u > p->hi ? p->hi : u;
}

/* ---------------------------------------------------------------- numbers --- */
#define ASP ((float)FB_W / (float)FB_H)      /* the picture's width (its height is 1) */
#define IASP ((float)FB_H / (float)FB_W)
#define TURNS 0.15915494f                    /* a radian, in turns */
#define FAR 1e4f                             /* no coordinate goes past this: a float to an int stays an int */

static inline float lim(float x, float l) { return x > -l ? (x < l ? x : l) : -l; }   /* (not a number: -l) */
static inline float unit(float x) { return x > 0.0f ? (x < 1.0f ? x : 1.0f) : 0.0f; }
static inline int32_t ifloor(float x)
{
    int32_t i = (int32_t)x;
    return x < (float)i ? i - 1 : i;
}
static float wrap(float v, float p)          /* 0 .. p */
{
    v = lim(v, 1e6f);
    v -= p * (float)ifloor(v / p);
    return v >= 0.0f && v < p ? v : 0.0f;
}
static float sstep(float a, float b, float x)   /* 0 below a, 1 above b */
{
    float t = unit((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
#define LUM(r, g, b) (0.2125f * (r) + 0.7154f * (g) + 0.0721f * (b))

static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

/* ------------------------------------------------------- the row operations --- */
enum { OP_FILL, OP_AFFINE, OP_CLAMP, OP_REPEAT, OP_MREPEAT, OP_KALEID, OP_PIXELATE, OP_SCROLL, OP_MIRROR,
       OP_MOD, OP_MODROT, OP_MODSCA,
       OP_OSC, OP_NOISE, OP_VORONOI, OP_SHAPE, OP_GRADIENT, OP_BUF, OP_COPY, OP_CONST, OP_TABLE, OP_TONE, OP_BLEND,
       OP_STORE,
       OP_NONE };                /* nothing reads what it made (prune) */
enum { F_RGB = 1u, F_ALPHA = 2u, F_RGB2 = 4u, F_ALPHA2 = 8u,   /* the colour's channels; the second picture's */
       F_BUF = 16u };            /* a buffer's in it: as bytes, 1 can come back as a little less */
typedef struct {
    uint8_t op, s, d, fl;        /* registers: from, to */
    uint8_t b, k;                /* the second picture's; the color or blend node's place in its group */
    int32_t n;
    float f[8];
    const float *t[4];           /* tables */
    const void *px;              /* a buffer's picture, a lattice */
} op_t;

#define CHUNK 80u                /* half a row */
#define UVREGS 10u
#define CREGS (LG_STACK + 1u)
#define NOTHING CREGS            /* a colour's register that is none: all 0 */
#define OPS 120u
#define TAB 257u                 /* a table: 256 steps and the end */
#define AUX (TAB * 20u)
#define LAT 32u                  /* noise: LAT x LAT points, then it repeats */
#define VCELL 16u                /* voronoi: VCELL x VCELL cells */
#define SLOTS (LG_MAX / 2u)      /* as many sources as a chain can have */
typedef union {
    int16_t n[LAT * LAT];
    float v[2][VCELL * VCELL];
} slot_t;

typedef struct { int32_t reg; uint32_t same; float m[6], far; } uv_t;   /* coordinates: a register's (-1: the pixels' own)
                                  * through a matrix; same: that matrix does nothing; far: how far out they get */
typedef struct { uint32_t reg, fl; } col_t;

static struct {
    uint32_t nop, naux, nslot, bad;
    op_t op[OPS];
    uint32_t ndo;                /* those to do, in their order: the others' work nobody reads (prune) */
    uint8_t todo[OPS];
    op_t none;                   /* where the operations of a chain that does not fit go */
    const lg_node_t *nd;
    uint8_t *out;
    const uint8_t *const *bufs;
    uint32_t gray;
    uint32_t uvref[UVREGS], cused, left;   /* left: sources to come */
    uint8_t start[LG_MAX], end[LG_MAX];    /* a blend's or modulate's branch: where it starts; a branch's source: the
                                            * node that takes it */
    uv_t kept[LG_MAX];           /* a blend's coordinates, for its branch */
} P PLAT_POOL;
static float aux[AUX] PLAT_POOL;
static slot_t slot[SLOTS] PLAT_POOL;
static float U[2][UVREGS][CHUNK], V[2][UVREGS][CHUNK], C[2][CREGS][4][CHUNK];   /* a set a core */
static uint8_t lat_ph[LAT * LAT], lat_rate[LAT * LAT];
#define LATQ 8128                /* the lattice's values: -127 .. 127, 64 a unit */
static int16_t sin_q[257];       /* LATQ x the sine, 256 a turn */
static uint16_t smooth[256];     /* the noise's steps between points, 0..256 */
uint32_t lg_fails;

void lg_init(void)
{
    uint32_t i;
    for (i = 0; i < 256u; i++) {
        float t = (float)i * (1.0f / 256.0f);
        sin_q[i] = (int16_t)((float)LATQ * fm_sin_turns(t));
        smooth[i] = (uint16_t)(256.0f * t * t * (3.0f - 2.0f * t));
    }
    sin_q[256] = sin_q[0];
    for (i = 0; i < LAT * LAT; i++) {
        uint32_t h = hash32(i + 1u);
        lat_ph[i] = (uint8_t)h;
        lat_rate[i] = (uint8_t)(1u + (h >> 8) % 3u);
    }
}

void lg_advance(lg_node_t *n, float dt)      /* (speeds add up here: turning one never makes the picture jump) */
{
    switch (n->type) {
    case ND_OSC: n->ph[0] = wrap(n->ph[0] + n->v[1] * n->v[0] * TURNS * dt, 1.0f); break;
    case ND_NOISE: n->ph[0] = wrap(n->ph[0] + n->v[1] * 0.25f * dt, 1.0f); break;
    case ND_NOISE1: n->ph[0] = wrap(n->ph[0] + n->v[0] * dt, 1024.0f); break;
    case ND_VORONOI:
    case ND_GRADIENT: n->ph[0] = wrap(n->ph[0] + n->v[n->type == ND_VORONOI] * TURNS * dt, 1.0f); break;
    case ND_ROTATE: n->ph[0] = wrap(n->ph[0] + n->v[1] * TURNS * dt, 1.0f); break;
    case ND_SCROLL:
        n->ph[0] = wrap(n->ph[0] + n->v[2] * dt, 1.0f);
        n->ph[1] = wrap(n->ph[1] + n->v[3] * dt, 1.0f);
        break;
    default: break;
    }
}

static op_t *emit(uint32_t op, uint32_t s, uint32_t d)
{
    op_t *o = &P.none;
    if (P.nop < OPS)
        o = &P.op[P.nop++];
    else
        P.bad = 1;
    o->op = (uint8_t)op;
    o->s = (uint8_t)s;
    o->d = (uint8_t)d;
    o->fl = o->b = o->k = 0;
    return o;
}
static float *aux_get(uint32_t n)            /* 0: no room */
{
    float *p = &aux[P.naux];
    if (P.naux + n > AUX)
        return 0;
    P.naux += n;
    return p;
}
static float *aux_spare(uint32_t n)          /* 0: no room, with what the sources to come need kept for them */
{
    return P.naux + n + P.left * (TAB + 24u) <= AUX ? aux_get(n) : 0;
}

/* ------------------------------------------------------------- coordinates --- */
static uint32_t uv_new(void)
{
    uint32_t r;
    for (r = 0; r < UVREGS; r++)
        if (!P.uvref[r]) {
            P.uvref[r] = 1;
            return r;
        }
    P.bad = 1;
    P.uvref[0]++;
    return 0;
}
static void uv_free(uv_t *c)
{
    if (c->reg >= 0)
        P.uvref[c->reg]--;
}
static void uv_copy(uv_t *d, const uv_t *s)
{
    uint32_t i;
    d->reg = s->reg;
    d->same = s->same;
    d->far = s->far;
    for (i = 0; i < 6u; i++)
        d->m[i] = s->m[i];
    if (d->reg >= 0)
        P.uvref[d->reg]++;
}
static void uv_id(uv_t *c)
{
    c->m[0] = c->m[4] = 1.0f;
    c->m[1] = c->m[2] = c->m[3] = c->m[5] = 0.0f;
    c->same = 1;
}
static void uv_pixels(uv_t *c)               /* the pixels' own: the middle of each */
{
    c->reg = -1;
    c->same = 1;
    c->m[0] = c->m[4] = 1.0f / (float)FB_H;
    c->m[1] = c->m[3] = 0.0f;
    c->m[2] = (0.5f - 0.5f * (float)FB_W) / (float)FB_H;
    c->m[5] = (0.5f - 0.5f * (float)FB_H) / (float)FB_H;
    c->far = 1.0f;
}
static void uv_bound(uint32_t d, uv_t *c, float far)
{
    if (!(far <= FAR)) {
        emit(OP_CLAMP, d, d);
        far = FAR;
    }
    c->far = far;
}
static void uv_need(uv_t *c)                 /* its matrix done: a register's coordinates as they are */
{
    uint32_t i, d;
    float w, h, a, b;
    op_t *o;
    if (c->reg >= 0 && c->same)
        return;
    d = c->reg >= 0 && P.uvref[c->reg] == 1u ? (uint32_t)c->reg : uv_new();
    o = emit(c->reg < 0 ? OP_FILL : OP_AFFINE, c->reg < 0 ? d : (uint32_t)c->reg, d);
    for (i = 0; i < 6u; i++)
        o->f[i] = lim(c->m[i], 1e6f);
    w = c->reg < 0 ? (float)FB_W : c->far;
    h = c->reg < 0 ? (float)FB_H : c->far;
    a = fm_fabsf(o->f[0]) * w + fm_fabsf(o->f[1]) * h + fm_fabsf(o->f[2]);
    b = fm_fabsf(o->f[3]) * w + fm_fabsf(o->f[4]) * h + fm_fabsf(o->f[5]);
    if (c->reg >= 0 && d != (uint32_t)c->reg)
        P.uvref[c->reg]--;
    c->reg = (int32_t)d;
    uv_id(c);
    uv_bound(d, c, fm_maxf(a, b));
}
static op_t *uv_op(uv_t *c, uint32_t op, float far)   /* an operation on them, in place if nobody else reads them. far, how
                                              * far out they are then: where it comes from c->far, uv_need(c) first (a
                                              * matrix still to do can take them much farther) */
{
    uint32_t s, d;
    op_t *o;
    uv_need(c);
    s = (uint32_t)c->reg;
    d = P.uvref[s] == 1u ? s : uv_new();
    o = emit(op, s, d);
    if (d != s)
        P.uvref[s]--;
    c->reg = (int32_t)d;
    uv_bound(d, c, far);
    return o;
}
static void affine(uv_t *t, float a, float b, float c, float d, float e, float f)   /* after what is there */
{
    float m[6];
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        m[i] = a * t->m[i] + b * t->m[i + 3u];
        m[i + 3u] = d * t->m[i] + e * t->m[i + 3u];
    }
    m[2] += c;
    m[5] += f;
    for (i = 0; i < 6u; i++)
        t->m[i] = lim(m[i], 1e6f);
    t->same = 0;
}
static void turn(uv_t *t, float turns)
{
    float w = wrap(turns, 1.0f), c = fm_sin_turns(wrap(w + 0.25f, 1.0f)), s = fm_sin_turns(w);
    affine(t, c, -s, 0.0f, s, c, 0.0f);
}

static float asin01(float x)                 /* 0..1 -> 0..pi/2 (to 7e-5) */
{
    return 1.5707963f - fm_sqrtf(1.0f - x) * (1.5707288f + x * (-0.2121144f + x * (0.0742610f - 0.0187293f * x)));
}

static void geometry(const lg_node_t *n, uv_t *c)
{
    op_t *o;
    float *t, a, b;
    uint32_t k, sides;
    switch (n->type) {
    case ND_ROTATE: turn(c, n->v[0] * TURNS + n->ph[0]); break;
    case ND_SCALE: affine(c, 1.0f / (n->v[0] * n->v[1]), 0.0f, 0.0f, 0.0f, 1.0f / (n->v[0] * n->v[2]), 0.0f); break;
    case ND_PIXELATE:
        uv_need(c);
        o = uv_op(c, OP_PIXELATE, 1.1f * c->far + 1.0f);
        o->f[0] = n->v[0];
        o->f[1] = n->v[1];
        o->f[2] = 1.0f / n->v[0];
        o->f[3] = 1.0f / n->v[1];
        break;
    case ND_REPEAT:
        o = uv_op(c, OP_REPEAT, 1.0f);
        for (k = 0; k < 4u; k++)
            o->f[k] = n->v[k];
        break;
    case ND_MREPEAT:
        o = uv_op(c, OP_MREPEAT, 1.0f);
        o->f[0] = n->v[0];
        o->f[1] = n->v[1];
        o->f[2] = n->v[3];
        o->t[0] = 0;
        if ((n->v[2] < 0.99f || n->v[2] > 1.01f) && (t = aux_spare(66)) != 0) {   /* the curve: a table, 0..1 */
            t[0] = 0.0f;
            for (k = 1; k < 66u; k++)
                t[k] = fm_powf((float)k * (1.0f / 64.0f), n->v[2]);
            o->t[0] = t;
        }
        break;
    case ND_KALEID:
        a = unit(n->v[2] < 0.995f ? n->v[2] : 1.0f);
        if (a <= 0.0f)
            break;
        sides = (uint32_t)lim(n->v[0] + 0.5f, 12.0f);
        sides = sides < 1u ? 1u : sides;
        if (!(t = aux_spare(2u * sides)))
            break;                           /* (no room: this one left out) */
        uv_need(c);
        o = uv_op(c, OP_KALEID, 1.5f * c->far + 1.0f);
        o->n = (int32_t)sides;
        o->f[0] = a;
        o->t[1] = 0;
        o->t[0] = t;
        for (k = 0; k < sides; k++) {   /* a side's middle, turned to face right */
            b = ((float)k + 0.5f) / (float)sides;
            t[2u * k] = fm_sin_turns(wrap(b + 0.25f, 1.0f));
            t[2u * k + 1u] = fm_sin_turns(b);
        }
        if (n->v[1] > 0.005f && (t = aux_spare(2u * 66u)) != 0) {   /* the folds rounded off: another angle for each */
            for (k = 0; k < 66u; k++) {
                b = asin01(unit(fm_sin_turns((float)(k < 64u ? k : 64u) * (0.25f / 64.0f))) / (n->v[1] + 1.0f)) * 2.0f
                    / (float)sides * TURNS;
                t[2u * k] = fm_sin_turns(wrap(b + 0.25f, 1.0f));
                t[2u * k + 1u] = fm_sin_turns(b);
            }
            o->t[1] = t;
        }
        break;
    case ND_SCROLL:
        o = uv_op(c, OP_SCROLL, 1.0f);
        o->f[0] = wrap(n->v[0] + n->ph[0], 1.0f) + 0.5f;
        o->f[1] = wrap(n->v[1] + n->ph[1], 1.0f) + 0.5f;
        break;
    default:                                 /* MIRROR */
        a = (n->v[0] - 0.5f) * ASP;
        uv_need(c);
        o = uv_op(c, OP_MIRROR, c->far + 2.0f * fm_fabsf(a));
        o->f[0] = a;
        break;
    }
}

/* ----------------------------------------------------------------- colours --- */
static inline void to_hsv(float r, float g, float b, float *h, float *s, float *v)   /* h in turns */
{
    float mx = r > g ? r : g, mn = r > g ? g : r, d;
    mx = b > mx ? b : mx;
    mn = b < mn ? b : mn;
    d = mx - mn;
    *v = mx;
    if (d < 1e-6f) {
        *h = *s = 0.0f;
        return;
    }
    *s = d / (mx + 1e-10f);
    d = (1.0f / 6.0f) / d;
    *h = mx == r ? (g - b) * d : mx == g ? 1.0f / 3.0f + (b - r) * d : 2.0f / 3.0f + (r - g) * d;
}
static inline float hsv_ch(float h, float s, float v)   /* one channel, h turned to it */
{
    float t = h - (float)ifloor(h);
    t = fm_fabsf(t * 6.0f - 3.0f) - 1.0f;
    return v * (1.0f + s * (unit(t) - 1.0f));
}

static float step_of(float x, const float *f)   /* posterize: x, 0..1, at the step it is on (f: as tone_set has them) */
{
    float t = x > 0.0f ? (float)(int32_t)(fm_powf(x, f[1]) * f[0] + 0.0001f) / f[0] : 0.0f;
    return t > 0.0f ? fm_powf(t, f[3]) : 0.0f;
}

/* a color node on n colours: a table, a constant (n = 1) or the pixels. fl: the channels there are; o->k the node */
static void tone(const op_t *o, float *const c[4], uint32_t n, uint32_t fl)
{
    const float *f = o->f, *lut = o->t[0];
    uint32_t x, k, nch = fl & F_RGB ? 3u : 1u;
    float *r = c[0], *g = fl & F_RGB ? c[1] : c[0], *b = fl & F_RGB ? c[2] : c[0], *q;
    switch (o->k | ND_BRIGHTNESS) {
    case ND_BRIGHTNESS:
        for (k = 0; k < nch; k++)
            for (x = 0, q = c[k]; x < n; x++)
                q[x] += f[0];
        break;
    case ND_CONTRAST:
        for (k = 0; k < nch; k++)
            for (x = 0, q = c[k]; x < n; x++)
                q[x] = lim((q[x] - 0.5f) * f[0] + 0.5f, 1e4f);
        break;
    case ND_INVERT:
        for (k = 0; k < nch; k++)
            for (x = 0, q = c[k]; x < n; x++)
                q[x] = q[x] * f[1] + f[0];
        break;
    case ND_POSTERIZE:
        for (k = 0; k < nch; k++) {
            if (n == 1u) {                   /* (a flat one can be just on a step) */
                c[k][0] = step_of(unit(c[k][0]), f);
                continue;
            }
            for (x = 0, q = c[k]; x < n; x++)
                q[x] = lut[(uint32_t)(unit(q[x]) * f[4] + f[2])];
        }
        break;
    case ND_SATURATE:                        /* (only where there is colour) */
        for (x = 0; x < n; x++) {
            float l = LUM(r[x], g[x], b[x]);
            r[x] = l + (r[x] - l) * f[0];
            g[x] = l + (g[x] - l) * f[0];
            b[x] = l + (b[x] - l) * f[0];
        }
        break;
    case ND_HUE:
        for (x = 0; x < n; x++) {
            float h, s, v;
            to_hsv(r[x], g[x], b[x], &h, &s, &v);
            h = lim(h, 8.0f) + f[0];
            r[x] = hsv_ch(h, s, v);
            g[x] = hsv_ch(h + 2.0f / 3.0f, s, v);
            b[x] = hsv_ch(h + 1.0f / 3.0f, s, v);
        }
        break;
    case ND_COLORAMA:                        /* hue, saturation and value all moved on, and round again */
        for (x = 0; x < n; x++) {
            float h, s, v, t;
            to_hsv(r[x], g[x], b[x], &h, &s, &v);
            h = lim(h, 8.0f) + f[0];
            s = lim(s, 100.0f) + f[0];
            v = lim(v, 1e3f) + f[0];
            t = hsv_ch(h, s, v);
            c[0][x] = t - (float)ifloor(t);
            t = hsv_ch(h + 2.0f / 3.0f, s, v);
            c[1][x] = t - (float)ifloor(t);
            t = hsv_ch(h + 1.0f / 3.0f, s, v);
            c[2][x] = t - (float)ifloor(t);
        }
        break;
    case ND_THRESH:
        for (x = 0; x < n; x++)
            c[0][x] = sstep(f[0] - f[1], f[0] + f[1], fl & F_RGB ? LUM(r[x], g[x], b[x]) : r[x]);
        break;
    case ND_LUMA:                            /* the dark parts go: black, and see-through to a layer */
        for (x = 0; x < n; x++) {
            float a = sstep(f[0] - f[1], f[0] + f[1], fl & F_RGB ? LUM(r[x], g[x], b[x]) : r[x]);
            for (k = 0; k < nch; k++)
                c[k][x] *= a;
            c[3][x] = a;
        }
        break;
    case ND_COLOR:                           /* f: a factor and what is added, a channel each; fl2 says how many */
        for (k = o->n ? 3u : nch; k-- > 0u;) {
            const float *from = fl & F_RGB ? c[k] : c[0];
            for (x = 0, q = c[k]; x < n; x++)
                q[x] = from[x] * f[k] + f[k + 4u];
        }
        if (fl & F_ALPHA)
            for (x = 0, q = c[3]; x < n; x++)
                q[x] = q[x] * f[3] + f[7];
        else if (f[3] + f[7] < 0.999f || f[3] + f[7] > 1.001f)
            for (x = 0, q = c[3]; x < n; x++)
                q[x] = f[3] + f[7];
        break;
    default:                                 /* SHIFT */
        for (k = 3u; k-- > 0u;) {
            const float *from = fl & F_RGB ? c[k] : c[0];
            for (x = 0, q = c[k]; x < n; x++) {
                float t = lim(from[x], 1e4f) + f[k];
                q[x] = t - (float)ifloor(t);
            }
        }
        break;
    }
}

static float ptab[256];                      /* posterize for a table: used at once */
static uint32_t tone_set(const lg_node_t *n, op_t *o, uint32_t fl, float *lut)   /* its numbers -> the channels after
                                                         * it, ~0: it does nothing here (o->k set) */
{
    uint32_t i, k = n->type & 15u;
    float a;
    o->k = (uint8_t)k;
    o->n = 0;
    o->f[0] = n->v[0];
    o->f[1] = n->v[1];
    switch (n->type) {
    case ND_SATURATE:
    case ND_HUE: return fl & F_RGB ? fl : ~0u;   /* (gray has no hue) */
    case ND_COLORAMA: return n->v[0] > 0.0f || n->v[0] < 0.0f ? fl | F_RGB : ~0u;
    case ND_THRESH:
    case ND_LUMA:
        o->f[1] = fm_maxf(n->v[1], 0.0005f);
        return n->type == ND_LUMA ? fl | F_ALPHA : fl & ~(uint32_t)F_RGB;
    case ND_INVERT:
        o->f[1] = 1.0f - 2.0f * n->v[0];
        return fl;
    case ND_POSTERIZE:
        o->f[0] = (float)(int32_t)fm_maxf(n->v[0] + 0.01f, 1.0f);
        o->f[3] = 1.0f / n->v[1];
        a = 0.0f;                            /* the table's places, 0 .. 255: the bytes; with a buffer in it */
        o->f[4] = 255.0f;
        o->f[2] = 0.5f;
        if (!(fl & F_BUF)) {                 /* else the last, all white, is for just 1 (or there is a line along osc's
                                              * crests), and the others where most of the flat colours the knobs give are on
                                              * the right side of a step */
            a = -0.479f;
            o->f[4] = 254.006f;
            o->f[2] = 0.999f;
        }
        lut[0] = 0.0f;
        for (i = 1; i < 255u; i++)
            lut[i] = step_of(((float)i + a) / o->f[4], o->f);
        lut[255] = step_of(1.0f, o->f);
        o->t[0] = lut;
        return fl;
    case ND_COLOR:
        for (i = 0; i < 4u; i++) {           /* below 0: that much of what is missing */
            a = n->v[i];
            o->f[i] = a;
            o->f[i + 4u] = a < 0.0f ? -a : 0.0f;
        }
        if (fl & F_RGB || o->f[0] != o->f[1] || o->f[0] != o->f[2])
            fl |= F_RGB;
        o->n = (fl & F_RGB) != 0;
        a = fm_fabsf(n->v[3]);
        if (n->v[3] < 0.0f)
            a = 0.0f;                        /* (all there: nothing missing) */
        if (!(fl & F_ALPHA) && (a < 0.999f || a > 1.001f))
            fl |= F_ALPHA;
        return fl;
    case ND_SHIFT:
        for (i = 0; i < 3u; i++)
            o->f[i] = n->v[i];
        return fl | F_RGB;
    default: return fl;
    }
}

/* ----------------------------------------------------------------- sources --- */
static slot_t *slot_get(void)
{
    if (P.nslot < SLOTS)
        return &slot[P.nslot++];
    P.bad = 1;
    return &slot[0];
}
static const void *noise_points(float ph)    /* every point its own slow sine: the noise changes in place. Between the
                                              * sine's points too: slow noise glides, it does not tick */
{
    int16_t *l = slot_get()->n;
    uint32_t i, t = (uint32_t)(ph * 65536.0f);
    for (i = 0; i < LAT * LAT; i++) {
        uint32_t p = ((uint32_t)lat_ph[i] << 8) + t * lat_rate[i], k = p >> 8 & 255u;
        l[i] = (int16_t)(sin_q[k] + ((sin_q[k + 1u] - sin_q[k]) * (int32_t)(p & 255u) >> 8));
    }
    return l;
}
static const void *cell_points(float ph)     /* each cell's point, going round its cell */
{
    slot_t *s = slot_get();
    uint32_t i;
    for (i = 0; i < VCELL * VCELL; i++) {
        uint32_t h = hash32(i + 77u);
        s->v[0][i] = 0.5f + 0.5f * fm_sin_turns(wrap(ph + (float)(h & 0xFFFFu) * (1.0f / 65536.0f), 1.0f));
        s->v[1][i] = 0.5f + 0.5f * fm_sin_turns(wrap(ph + (float)(h >> 16) * (1.0f / 65536.0f), 1.0f));
    }
    return s;
}
static float hash1(int32_t i) { return (float)(hash32((uint32_t)i + 9u) & 0xFFFFu) * (1.0f / 32767.5f) - 1.0f; }

/* a picture's source, and the color nodes after it that can work on its table: a col_t under way */
typedef struct {
    uint32_t reg, fl;
    uint32_t n;                  /* its table's length: TAB, 1 a constant; 0 none (its pixels are there) */
    float *t[4];
} leaf_t;

static void leaf_channel(leaf_t *l, uint32_t k)
{
    if (!l->t[k])
        l->t[k] = aux_get(l->n);
}
static uint32_t col_new(void)
{
    if (P.cused >= CREGS) {
        P.bad = 1;
        return CREGS - 1u;
    }
    return P.cused++;
}

static void source(const lg_node_t *n, uv_t *c, leaf_t *l)
{
    op_t *o;
    float a, b, w, *t;
    uint32_t i, k, d = col_new();
    l->reg = d;
    l->fl = 0;
    l->n = 0;
    for (k = 0; k < 4u; k++)
        l->t[k] = 0;
    P.left--;
    switch (n->type) {
    case ND_OSC:
        uv_need(c);
        a = n->v[0] * TURNS * 256.0f;
        o = emit(OP_OSC, (uint32_t)c->reg, d);
        o->f[0] = a * IASP;
        o->f[1] = a * 0.5f + 256.0f * n->ph[0];
        l->n = TAB;
        w = wrap(n->v[2] * TURNS, 1.0f);
        leaf_channel(l, 0);
        if (w > 0.0005f && w < 0.9995f && (l->t[1] = aux_spare(2u * TAB)) != 0) {
            l->t[2] = l->t[1] + TAB;
            l->fl = F_RGB;
        }
        for (k = 0; k < (l->fl ? 3u : 1u); k++) {
            for (i = 0; l->t[k] && i < TAB; i++)
                l->t[k][i] = lim(0.5f * fm_sin_turns(wrap((float)i * (1.0f / 256.0f)
                                                          + (l->fl ? ((float)k - 1.0f) * w : 0.0f), 1.0f)), 0.49996f) + 0.5f;
                                             /* (not quite 0 to 1: posterize has a step for just 1, inverted or not) */
        }
        break;
    case ND_NOISE:
        turn(c, 0.09f);                      /* its points off the picture's own across and down: less like a grid */
        uv_need(c);
        o = emit(OP_NOISE, (uint32_t)c->reg, d);
        o->f[0] = n->v[0] * (0.75f * 256.0f);
        o->px = noise_points(n->ph[0]);
        l->n = TAB;
        leaf_channel(l, 0);
        for (i = 0; l->t[0] && i < TAB; i++)
            l->t[0][i] = ((float)i - 128.0f) * (1.0f / 128.0f);
        break;
    case ND_VORONOI:
        uv_need(c);
        o = emit(OP_VORONOI, (uint32_t)c->reg, d);
        o->f[0] = n->v[0] * 0.75f;
        o->f[1] = n->v[2];
        o->px = cell_points(n->ph[0]);
        l->n = TAB;
        leaf_channel(l, 0);
        for (i = 0; l->t[0] && i < TAB; i++)
            l->t[0][i] = (float)i * (1.0f / 256.0f);
        break;
    case ND_SHAPE:
        uv_need(c);
        o = emit(OP_SHAPE, (uint32_t)c->reg, d);
        k = (uint32_t)lim(n->v[0] + 0.5f, 11.0f) + 2u;
        o->n = k > 12u ? 0 : (int32_t)k;
        t = aux_get(2u * 12u);
        o->t[0] = t ? t : aux;
        for (i = 0; t && i < (uint32_t)o->n; i++) {   /* a flat side down */
            a = (float)i / (float)o->n;
            t[2u * i] = fm_sin_turns(a);
            t[2u * i + 1u] = fm_sin_turns(wrap(a + 0.25f, 1.0f));
        }
        l->n = TAB;
        leaf_channel(l, 0);
        a = n->v[1];
        b = a + fm_maxf(n->v[2], 0.012f);    /* (half a pixel at least) */
        w = b > 2.0f ? b * 1.001f : 2.0f;    /* (the table's end: black there) */
        o->f[0] = 512.0f / w;
        for (i = 0; l->t[0] && i < TAB; i++)
            l->t[0][i] = 1.0f - sstep(a, b, (float)i * (1.0f / 256.0f) * w);
        break;
    case ND_NOISE1:
    case ND_SOLID:
        l->n = 1;
        for (k = 0; k < 4u; k++)
            leaf_channel(l, k);
        if (!l->t[3])
            break;
        if (n->type == ND_NOISE1) {
            a = wrap(n->ph[0] + n->v[1], 1024.0f);
            i = (uint32_t)a;
            a = sstep(0.0f, 1.0f, a - (float)i);
            l->t[0][0] = hash1((int32_t)i) * (1.0f - a) + hash1((int32_t)(i + 1u) & 1023) * a;
        } else {
            for (k = 0; k < 4u; k++)
                l->t[k][0] = n->v[k];
            l->fl = F_RGB | (n->v[3] < 0.999f || n->v[3] > 1.001f ? F_ALPHA : 0u);
            if (n->v[0] == n->v[1] && n->v[0] == n->v[2])
                l->fl &= ~(uint32_t)F_RGB;
        }
        break;
    case ND_GRADIENT:
        uv_need(c);
        o = emit(OP_GRADIENT, (uint32_t)c->reg, d);
        o->f[0] = fm_sin_turns(n->ph[0]);
        l->fl = F_RGB;
        break;
    default:                                 /* a buffer */
        k = n->type - ND_O0;
        l->fl = F_BUF | (P.gray >> k & 1u ? 0u : F_RGB);
        if (c->reg < 0 && c->same) {
            o = emit(OP_COPY, 0, d);         /* pixel for pixel: exactly what is there */
        } else {
            uv_need(c);
            o = emit(OP_BUF, (uint32_t)c->reg, d);
        }
        o->fl = (uint8_t)l->fl;
        o->px = P.bufs[k];
        break;
    }
    if (l->n && !l->t[0])
        P.bad = 1;
    uv_free(c);
}

static void leaf_done(leaf_t *l)             /* its table to pixels */
{
    op_t *o;
    uint32_t k;
    if (!l->n)
        return;
    o = emit(l->n == 1u ? OP_CONST : OP_TABLE, l->reg, l->reg);
    o->fl = (uint8_t)l->fl;
    for (k = 0; k < 4u; k++) {
        o->t[k] = l->t[k] ? l->t[k] : aux;
        o->f[k] = o->t[k][0];
    }
    l->n = 0;
}

static void color(const lg_node_t *n, leaf_t *l)
{
    uint32_t fl, k;
    op_t *o;
    if (l->n) {                              /* on its table: free, for any picture */
        op_t t;
        fl = tone_set(n, &t, l->fl, ptab);
        if (fl == ~0u)
            return;
        k = (fl & F_RGB && !l->t[1] ? 2u * l->n : 0u) + (fl & F_ALPHA && !l->t[3] ? l->n : 0u);
        if (P.naux + k + P.left * (TAB + 24u) <= AUX) {   /* (room for the sources to come first) */
            if (fl & F_RGB) {
                leaf_channel(l, 1);
                leaf_channel(l, 2);
            }
            if (fl & F_ALPHA)
                leaf_channel(l, 3);
            tone(&t, l->t, l->n, l->fl);
            l->fl = fl;
            return;
        }
        leaf_done(l);
    }
    {
        float *lut = 0;
        if (n->type == ND_POSTERIZE && !(lut = aux_spare(256)))
            return;                          /* (no room: this one left out) */
        o = emit(OP_TONE, l->reg, l->reg);
        fl = tone_set(n, o, l->fl, lut);
        if (fl == ~0u) {
            P.nop--;
            return;
        }
        o->fl = (uint8_t)l->fl;
        l->fl = fl;
    }
}

/* -------------------------------------------------------------- the chain --- */
/* nodes s..e (one picture: its source at s), seen at c -> its colour's register and channels. Calls itself for the
 * branches (LG_STACK deep at most) */
static col_t picture(uint32_t s, uint32_t e, uv_t *c)
{
    uint32_t i;
    leaf_t l;
    col_t r;
    uv_t here;
    op_t *o;
    uv_copy(&here, c);
    for (i = e; i > s; i--) {
        const lg_node_t *n = &P.nd[i];
        uint32_t g = LG_GROUP(n->type);
        if (g == GR_GEOMETRY) {
            if (!n->off)
                geometry(n, &here);
        } else if (g >= GR_BLEND) {
            if (n->off) {
                ;
            } else if (g == GR_BLEND) {
                uv_copy(&P.kept[i], &here);
            } else {                         /* the branch first: it moves the points */
                float amt = n->v[0];
                if (here.reg >= 0)
                    uv_need(&here);
                r = picture(P.start[i], i - 1u, &here);
                uv_need(&here);
                o = uv_op(&here, n->type == ND_MODULATE ? OP_MOD : n->type == ND_MODROTATE ? OP_MODROT : OP_MODSCA,
                          n->type == ND_MODULATE ? here.far + 180.0f * fm_fabsf(amt)
                          : n->type == ND_MODROTATE ? 1.5f * here.far + 1.0f : 1e9f);
                o->b = (uint8_t)r.reg;
                o->fl = (uint8_t)r.fl;
                if (n->type == ND_MODULATE) {
                    o->f[0] = amt * ASP;
                    o->f[1] = -amt;
                } else {
                    o->f[0] = n->type == ND_MODROTATE ? amt * TURNS : amt;
                    o->f[1] = n->type == ND_MODROTATE ? n->v[1] * TURNS : n->v[1];
                }
                P.cused--;                   /* (its colour: the last taken) */
            }
            i = P.start[i];                  /* (the loop goes on before the branch) */
        }
    }
    source(&P.nd[s], &here, &l);
    for (i = s + 1u; i <= e; i++) {
        const lg_node_t *n = &P.nd[i];
        uint32_t g = LG_GROUP(n->type);
        if (g == GR_COLOR) {
            if (!n->off)
                color(n, &l);
        } else if (g == GR_SOURCE) {         /* a branch: to the node that takes it */
            uint32_t j = P.end[i];
            n = &P.nd[j];
            if (!n->off && LG_GROUP(n->type) == GR_BLEND) {
                leaf_done(&l);
                r = picture(i, j - 1u, &P.kept[j]);
                uv_free(&P.kept[j]);
                o = emit(OP_BLEND, r.reg, l.reg);
                o->k = (uint8_t)(n->type & 15u);
                o->f[0] = n->v[0];
                o->fl = (uint8_t)(l.fl | (r.fl & F_RGB ? F_RGB2 : 0u) | (r.fl & F_ALPHA ? F_ALPHA2 : 0u));
                P.cused--;
                l.fl |= r.fl & F_BUF;
                if (n->type == ND_MASK)
                    l.fl |= F_ALPHA;
                else if (r.fl & F_RGB)
                    l.fl |= F_RGB;
                if (n->type == ND_BLEND && r.fl & F_ALPHA)
                    l.fl |= F_ALPHA;
            }
            i = j;
        }
    }
    leaf_done(&l);
    r.reg = l.reg;
    r.fl = l.fl;
    return r;
}

/* What the picture does not need is left out of the list, never to a byte's difference: the picture a blend or a modulate
 * takes in none of (its amount 0: its sums are the same with 0 there), and whatever no operation after it reads (the
 * points a solid is drawn at). Only once the list is whole: what goes on a source's table, what has a colour, is settled
 * by then */
static void prune(void)
{
    uint32_t i, n = 0, uv = 0, col = 0;      /* bit r: register r is read further on */
    for (i = P.nop; i-- > 0u;) {
        op_t *o = &P.op[i];
        uint32_t s = 1u << o->s, d = 1u << o->d, k = o->k | ND_BLEND, fl = o->fl;
        if (o->op == OP_STORE) {
            col |= s;
        } else if (!((o->op <= OP_MODSCA ? uv : col) & d)) {
            o->op = OP_NONE;
        } else if (o->op <= OP_MODSCA) {
            uv &= ~d;
            uv |= o->op == OP_FILL ? 0u : s;
            if (o->op >= OP_MOD) {
                if (o->f[0] == 0.0f)
                    o->b = NOTHING;
                col |= 1u << o->b;
            }
        } else if (o->op < OP_COPY) {        /* a source, at its points */
            col &= ~d;
            uv |= s;
        } else if (o->op <= OP_CONST) {
            col &= ~d;
        } else if (o->op == OP_BLEND) {
            if (o->f[0] == 0.0f) {
                o->s = NOTHING;
                /* (it may still give the picture its colours or its opacity, or keep it in bounds) */
                if (((k == ND_BLEND && (fl & F_ALPHA || !(fl & F_ALPHA2))) || (k == ND_LAYER && !(fl & F_ALPHA))
                     || k == ND_ADD || k == ND_SUB || k == ND_DIFF) && (fl & F_RGB || !(fl & F_RGB2)))
                    o->op = OP_NONE;
            }
            col |= o->op == OP_NONE ? 0u : 1u << o->s;
        }
    }
    for (i = 0; i < P.nop; i++)
        if (P.op[i].op != OP_NONE)
            P.todo[n++] = (uint8_t)i;
    P.ndo = n;
}

int lg_prepare(const lg_node_t *n, uint32_t count, uint8_t *out, const uint8_t *const bufs[LG_BUFS], uint32_t gray)
{
    uint32_t i, sp = 0, st[LG_STACK + 1u];
    uv_t c;
    col_t r;
    op_t *o;
    P.nop = P.naux = P.nslot = P.bad = P.cused = P.left = 0;
    P.nd = n;
    P.out = out;
    P.bufs = bufs;
    P.gray = gray;
    for (i = 0; i < UVREGS; i++)
        P.uvref[i] = 0;
    for (i = 0; i < count; i++) {            /* the branches: which source each node that takes one takes */
        if (LG_GROUP(n[i].type) == GR_SOURCE) {
            if (sp >= LG_STACK)
                break;
            st[sp++] = i;
            P.left++;
        } else if (LG_BINARY(n[i].type)) {
            if (sp < 2u)
                break;
            P.start[i] = (uint8_t)st[--sp];
            P.end[st[sp]] = (uint8_t)i;
        } else if (!sp) {
            break;
        }
    }
    r.reg = r.fl = 0;
    if (i == count && sp == 1u) {
        uv_pixels(&c);
        r = picture(0, count - 1u, &c);
    } else {
        P.bad = 1;
    }
    if (P.bad) {                             /* (none should: black, and counted) */
        lg_fails++;
        P.nop = 0;
        r.reg = r.fl = 0;
        o = emit(OP_CONST, 0, 0);
        o->f[0] = 0.0f;
        P.bad = 0;
    }
    o = emit(OP_STORE, r.reg, 0);
    if (P.bad) {                             /* (the list just full: its last one gives way) */
        P.nop = OPS - 1u;
        o = emit(OP_STORE, r.reg, 0);
        lg_fails++;
    }
    o->fl = (uint8_t)r.fl;
    prune();
    return !(r.fl & F_RGB);
}
#ifdef PLAT_HOST
uint32_t lg_ops(void) { return P.ndo; }
#endif

/* ------------------------------------------------------------------- rows --- */
static inline int32_t noise_at(const int16_t *l, uint32_t ix, uint32_t iy, int32_t wx, int32_t wy)   /* +-127 << 18 */
{
    const int16_t *r0 = l + (iy & (LAT - 1u)) * LAT, *r1 = l + ((iy + 1u) & (LAT - 1u)) * LAT;
    uint32_t x0 = ix & (LAT - 1u), x1 = (ix + 1u) & (LAT - 1u);
    int32_t a = (r0[x0] * 256 + (r0[x1] - r0[x0]) * wx) >> 4, b = (r1[x0] * 256 + (r1[x1] - r1[x0]) * wx) >> 4;
    return a * 256 + (b - a) * wy;
}

static inline float angle(float a, float b)  /* the angle of a, b, in turns 0..1, roughly (to 0.0006) */
{
    float aa = fm_fabsf(a), ab = fm_fabsf(b), t;
    if (aa + ab < 1e-9f)
        return 0.0f;
    t = aa > ab ? ab / aa : aa / ab;
    t = t * (0.125f + 0.0434f * (1.0f - t));
    if (ab > aa)
        t = 0.25f - t;
    if (a < 0.0f)
        t = 0.5f - t;
    return b < 0.0f ? 1.0f - t : t;
}

static void op_kaleid(const op_t *o, const float *u, const float *v, float *du, float *dv)
{
    float n = (float)o->n, amt = o->f[0];
    const float *cs = o->t[0], *rnd = o->t[1];
    int32_t ni = o->n;
    uint32_t x;
    for (x = 0; x < CHUNK; x++) {            /* the angle only picks the side: a rough one will do, the two sides meet
                                              * as mirror images there */
        float a = u[x], b = -v[x], c, s, p, q;
        int32_t k = (int32_t)(angle(a, b) * n);
        if (k >= ni)
            k = ni - 1;
        c = cs[2 * k];
        s = cs[2 * k + 1];
        p = a * c + b * s;
        q = fm_fabsf(b * c - a * s);
        if (rnd) {
            float r = fm_sqrtf(p * p + q * q), t = angle(p, q) * n * 128.0f;
            int32_t i;
            t = t < 64.0f ? t : 64.0f;
            i = (int32_t)t;
            t -= (float)i;
            p = r * (rnd[2 * i] + (rnd[2 * i + 2] - rnd[2 * i]) * t);
            q = r * (rnd[2 * i + 1] + (rnd[2 * i + 3] - rnd[2 * i + 1]) * t);
        }
        p -= 0.5f * ASP;                     /* the folded picture hangs from the source's lower left corner */
        q = 0.5f - q;
        du[x] = a + (p - a) * amt;
        dv[x] = v[x] + (q - v[x]) * amt;
    }
}

static void op_repeat(const op_t *o, const float *u, const float *v, float *du, float *dv)
{
    float nx = o->f[0] * IASP, cx = o->f[0] * 0.5f, ny = -o->f[1], cy = o->f[1] * 0.5f, ox = o->f[2], oy = o->f[3];
    uint32_t x;
    for (x = 0; x < CHUNK; x++) {
        float a = u[x] * nx + cx, b = v[x] * ny + cy;
        if (ifloor(b) & 1)
            a += ox;
        if (ifloor(a) & 1)
            b += oy;
        du[x] = (a - (float)ifloor(a) - 0.5f) * ASP;
        dv[x] = 0.5f - (b - (float)ifloor(b));
    }
}

static inline float fold(float a, const float *t)   /* there and back again: 0..1 -> -1..1, 1..2 back; t its curve */
{
    float w = a - 2.0f * (float)ifloor(a * 0.5f), s;
    int32_t i;
    w = w < 1.0f ? 2.0f * w - 1.0f : 3.0f - 2.0f * w;
    if (!t)
        return w;
    s = unit(fm_fabsf(w)) * 64.0f;
    i = (int32_t)s;
    s = t[i] + (t[i + 1] - t[i]) * (s - (float)i);
    return w < 0.0f ? -s : s;
}
static void op_mrepeat(const op_t *o, const float *u, const float *v, float *du, float *dv)
{
    float nx = o->f[0] * IASP, cx = o->f[0] * 0.5f, ny = -o->f[1], cy = o->f[1] * 0.5f, ox = o->f[2];
    const float *t = o->t[0];
    uint32_t x;
    for (x = 0; x < CHUNK; x++) {
        float a = u[x] * nx + cx, b = v[x] * ny + cy;
        if (ifloor(b) & 1)
            a += ox;
        du[x] = fold(a, t) * (0.5f * ASP);
        dv[x] = fold(b, t) * -0.5f;
    }
}

static void op_voronoi(const op_t *o, const float *u, const float *v, float *d)
{
    const slot_t *s = (const slot_t *)o->px;
    float sc = o->f[0], blend = o->f[1], px[9], py[9], sh[9];
    int32_t cx = 0x7FFFFFFF, cy = 0x7FFFFFFF;
    uint32_t x, k;
    for (x = 0; x < CHUNK; x++) {
        float a = u[x] * sc, b = v[x] * sc, best = 1e9f, w = 0.0f;
        int32_t i = ifloor(a), j = ifloor(b);
        if (i != cx || j != cy) {            /* another cell: the points round it */
            cx = i;
            cy = j;
            for (k = 0; k < 9u; k++) {
                int32_t ii = i + (int32_t)(k % 3u) - 1, jj = j + (int32_t)(k / 3u) - 1;
                uint32_t q = ((uint32_t)jj & (VCELL - 1u)) * VCELL + ((uint32_t)ii & (VCELL - 1u));
                px[k] = (float)ii + s->v[0][q];
                py[k] = (float)jj + s->v[1][q];
                sh[k] = 0.3f * s->v[0][q] + 0.6f * s->v[1][q];
            }
        }
        for (k = 0; k < 9u; k++) {
            float dx = px[k] - a, dy = py[k] - b, e = dx * dx + dy * dy;
            if (e < best) {
                best = e;
                w = sh[k];
            }
        }
        d[x] = unit(w * (1.0f - blend * fm_sqrtf(best))) * 255.99f;
    }
}

static void op_shape(const op_t *o, const float *u, const float *v, float *d)   /* 256 = 2 (or where its edge ends, past
                                              * that), half the picture's height 1 */
{
    uint32_t x, k;
    float per = o->f[0];
    if (!o->n) {
        for (x = 0; x < CHUNK; x++)
            d[x] = fm_sqrtf(u[x] * u[x] + v[x] * v[x]);
    } else {                                 /* how far out along the side it is nearest */
        for (x = 0; x < CHUNK; x++)
            d[x] = 0.0f;
        for (k = 0; k < (uint32_t)o->n; k++) {
            float cx = o->t[0][2u * k], cy = o->t[0][2u * k + 1u];
            for (x = 0; x < CHUNK; x++) {
                float t = u[x] * cx + v[x] * cy;
                if (t > d[x])
                    d[x] = t;
            }
        }
    }
    for (x = 0; x < CHUNK; x++) {
        float t = d[x] * per;
        d[x] = t < 255.99f ? t : 255.99f;
    }
}

/* a picture's bytes: brightness, and the two colour differences of each pair of pixels (128: none). Their exact
 * opposites here and in put(): a picture read and written again is the same picture */
#define Y_R 0.299f
#define Y_G 0.587f
#define Y_B 0.114f
#define CB_K 1.772f                          /* b - y at a full Cb */
#define CR_K 1.402f

static inline void get(const uint8_t *yp, const uint8_t *cp, uint32_t x, uint32_t rgb, float *const c[4], uint32_t to)
{
    float y = (float)yp[x] * (1.0f / 255.0f), cb, cr;
    if (!rgb) {
        c[0][to] = y;
        return;
    }
    cb = (float)((int32_t)cp[x & ~1u] - 128) * (CB_K / 255.0f);
    cr = (float)((int32_t)cp[x | 1u] - 128) * (CR_K / 255.0f);
    c[0][to] = y + cr;
    c[1][to] = y - (Y_R / Y_G) * cr - (Y_B / Y_G) * cb;
    c[2][to] = y + cb;
}
static inline int32_t toward0(float x) { return x < 0.0f ? -(int32_t)(0.03f - x) : (int32_t)(x + 0.03f); }

static void put(uint8_t *yp, uint8_t *cp, float *const c[4], uint32_t rgb)   /* rounded down: what a buffer fades
                                                                 * out goes all the way to black */
{
    uint32_t x;
    if (!rgb) {
        for (x = 0; x < CHUNK; x++) {
            yp[x] = (uint8_t)(int32_t)(unit(c[0][x]) * 255.0f + 0.03f);
            cp[x] = 128u;
        }
        return;
    }
    for (x = 0; x < CHUNK; x += 2u) {
        float r = unit(c[0][x]), g = unit(c[1][x]), b = unit(c[2][x]), y = Y_R * r + Y_G * g + Y_B * b;
        float r1 = unit(c[0][x + 1u]), g1 = unit(c[1][x + 1u]), b1 = unit(c[2][x + 1u]),
              y1 = Y_R * r1 + Y_G * g1 + Y_B * b1, ys = y + y1;
        yp[x] = (uint8_t)(int32_t)(y * 255.0f + 0.03f);
        yp[x + 1u] = (uint8_t)(int32_t)(y1 * 255.0f + 0.03f);
        cp[x] = (uint8_t)(128 + toward0((b + b1 - ys) * (0.5f * 255.0f / CB_K)));
        cp[x + 1u] = (uint8_t)(128 + toward0((r + r1 - ys) * (0.5f * 255.0f / CR_K)));
    }
}

static void op_blend(const op_t *o, float *const d[4], float *const s[4])
{
    uint32_t x, k, fl = o->fl, n = fl & (F_RGB | F_RGB2) ? 3u : 1u;
    float m = o->f[0], *q;
    if ((o->k | ND_BLEND) == ND_MASK) {
        for (x = 0; x < CHUNK; x++) {
            float w = 1.0f - m + m * (fl & F_RGB2 ? LUM(s[0][x], s[1][x], s[2][x]) : s[0][x]);
            w = lim(w, 1e3f);
            for (k = 0; k < (fl & F_RGB ? 3u : 1u); k++)
                d[k][x] = lim(d[k][x] * w, 1e4f);
            d[3][x] = fl & F_ALPHA ? d[3][x] * w : w;
        }
        return;
    }
    for (k = n; k-- > 0u;) {                 /* (the first channel last: the others may still read it) */
        const float *a = fl & F_RGB ? d[k] : d[0], *b = fl & F_RGB2 ? s[k] : s[0];
        q = d[k];
        switch (o->k | ND_BLEND) {
        case ND_BLEND:
            for (x = 0; x < CHUNK; x++)
                q[x] = a[x] + (b[x] - a[x]) * m;
            break;
        case ND_LAYER:
            if (fl & F_ALPHA2)
                for (x = 0; x < CHUNK; x++)
                    q[x] = a[x] + (b[x] - a[x]) * unit(s[3][x]) * m;
            else
                for (x = 0; x < CHUNK; x++)
                    q[x] = a[x] + (b[x] - a[x]) * m;
            break;
        case ND_ADD:
            for (x = 0; x < CHUNK; x++)
                q[x] = a[x] + b[x] * m;
            break;
        case ND_SUB:
            for (x = 0; x < CHUNK; x++)
                q[x] = a[x] - b[x] * m;
            break;
        case ND_MULT:
            for (x = 0; x < CHUNK; x++)
                q[x] = lim(a[x] * (1.0f - m + b[x] * m), 1e4f);
            break;
        case ND_DIFF:
            for (x = 0; x < CHUNK; x++)
                q[x] = a[x] + (fm_fabsf(a[x] - b[x]) - a[x]) * m;
            break;
        default:                             /* SCREEN */
            for (x = 0; x < CHUNK; x++)
                q[x] = lim(a[x] + (b[x] - a[x] * b[x]) * m, 1e4f);
            break;
        }
    }
    if ((o->k | ND_BLEND) == ND_BLEND && fl & (F_ALPHA | F_ALPHA2)) {
        for (x = 0, q = d[3]; x < CHUNK; x++)
            q[x] = (fl & F_ALPHA ? q[x] : 1.0f) * (1.0f - m) + (fl & F_ALPHA2 ? s[3][x] : 1.0f) * m;
    } else if ((o->k | ND_BLEND) == ND_LAYER && fl & F_ALPHA) {
        for (x = 0, q = d[3]; x < CHUNK; x++)
            q[x] = unit(q[x] + (fl & F_ALPHA2 ? s[3][x] : 1.0f) * m);
    }
}

static const float none[CHUNK];              /* NOTHING's, each of its channels (only read) */
#define ROW(core, r) ((r) < CREGS ? C[core][r][0] : (float *)none)
#define NEXT(r) ((r) < CREGS ? CHUNK : 0u)   /* from a channel to the next */

static void half_row(uint32_t y, uint32_t x0, uint32_t core)
{
    uint32_t i, x, k;
    for (i = 0; i < P.ndo; i++) {
        const op_t *o = &P.op[P.todo[i]];
        const float *f = o->f;
        uint32_t coords = o->op <= OP_MODSCA;   /* what its registers are */
        float *u = U[core][coords || o->op < OP_COPY ? o->s : 0], *v = V[core][coords || o->op < OP_COPY ? o->s : 0];
        float *du = U[core][coords ? o->d : 0], *dv = V[core][coords ? o->d : 0];
        uint32_t r = coords ? o->b : o->d, next = NEXT(r);
        float *cr = ROW(core, r), *const c[4] = {cr, cr + next, cr + 2u * next, cr + 3u * next};
        float a, b;
        switch (o->op) {
        case OP_FILL:
            a = f[0] * (float)x0 + f[1] * (float)y + f[2];
            b = f[3] * (float)x0 + f[4] * (float)y + f[5];
            for (x = 0; x < CHUNK; x++) {
                du[x] = a + f[0] * (float)(int32_t)x;
                dv[x] = b + f[3] * (float)(int32_t)x;
            }
            break;
        case OP_AFFINE:
            for (x = 0; x < CHUNK; x++) {
                a = u[x];
                b = v[x];
                du[x] = f[0] * a + f[1] * b + f[2];
                dv[x] = f[3] * a + f[4] * b + f[5];
            }
            break;
        case OP_CLAMP:
            for (x = 0; x < CHUNK; x++) {
                du[x] = lim(u[x], FAR);
                dv[x] = lim(v[x], FAR);
            }
            break;
        case OP_REPEAT: op_repeat(o, u, v, du, dv); break;
        case OP_MREPEAT: op_mrepeat(o, u, v, du, dv); break;
        case OP_KALEID: op_kaleid(o, u, v, du, dv); break;
        case OP_PIXELATE:
            for (x = 0; x < CHUNK; x++) {
                du[x] = (((float)ifloor((u[x] * IASP + 0.5f) * f[0]) + 0.5f) * f[2] - 0.5f) * ASP;
                dv[x] = 0.5f - ((float)ifloor((0.5f - v[x]) * f[1]) + 0.5f) * f[3];
            }
            break;
        case OP_SCROLL:
            for (x = 0; x < CHUNK; x++) {
                a = u[x] * IASP + f[0];
                b = f[1] - v[x];
                du[x] = (a - (float)ifloor(a) - 0.5f) * ASP;
                dv[x] = 0.5f - (b - (float)ifloor(b));
            }
            break;
        case OP_MIRROR:
            for (x = 0; x < CHUNK; x++) {
                du[x] = u[x] > f[0] ? 2.0f * f[0] - u[x] : u[x];
                dv[x] = v[x];
            }
            break;
        case OP_MOD: {
            const float *g = o->fl & F_RGB ? c[1] : c[0];
            for (x = 0; x < CHUNK; x++) {
                a = lim(c[0][x], 100.0f);
                b = lim(g[x], 100.0f);
                du[x] = u[x] + a * f[0];
                dv[x] = v[x] + b * f[1];
            }
            break;
        }
        case OP_MODROT:
            for (x = 0; x < CHUNK; x++) {    /* the sine's table, between its steps */
                int32_t w = (int32_t)((lim(c[0][x], 100.0f) * f[0] + f[1]) * 65536.0f), j = w >> 8 & 255, z = w & 255;
                float s = (float)(sin_q[j] * 256 + (sin_q[j + 1] - sin_q[j]) * z) * (1.0f / (256.0f * (float)LATQ)), p;
                j = (j + 64) & 255;
                p = (float)(sin_q[j] * 256 + (sin_q[j + 1] - sin_q[j]) * z) * (1.0f / (256.0f * (float)LATQ));
                a = u[x];
                b = v[x];
                du[x] = p * a - s * b;
                dv[x] = s * a + p * b;
            }
            break;
        case OP_MODSCA: {
            const float *g = o->fl & F_RGB ? c[1] : c[0];
            for (x = 0; x < CHUNK; x++) {
                a = f[1] + f[0] * lim(c[0][x], 100.0f);
                b = f[1] + f[0] * lim(g[x], 100.0f);
                a = a > -0.001f && a < 0.001f ? 0.001f : a;
                b = b > -0.001f && b < 0.001f ? 0.001f : b;
                du[x] = u[x] / a;
                dv[x] = v[x] / b;
            }
            break;
        }
        case OP_OSC:
            for (x = 0; x < CHUNK; x++) {
                int32_t j;
                a = u[x] * f[0] + f[1];
                j = ifloor(a);
                c[0][x] = (float)(j & 255) + (a - (float)j);
            }
            break;
        case OP_NOISE: {
            const int16_t *l = (const int16_t *)o->px;
            for (x = 0; x < CHUNK; x++) {
                int32_t p = (int32_t)(u[x] * f[0]), q = (int32_t)(v[x] * f[0]);
                c[0][x] = 128.0f + (127.9f / (127.0f * 262144.0f))
                                   * (float)noise_at(l, (uint32_t)(p >> 8), (uint32_t)(q >> 8), smooth[p & 255],
                                                     smooth[q & 255]);
            }
            break;
        }
        case OP_VORONOI: op_voronoi(o, u, v, c[0]); break;
        case OP_SHAPE: op_shape(o, u, v, c[0]); break;
        case OP_GRADIENT:
            for (x = 0; x < CHUNK; x++) {
                c[0][x] = u[x] * IASP + 0.5f;
                c[1][x] = 0.5f - v[x];
                c[2][x] = f[0];
            }
            break;
        case OP_BUF: {
            const uint8_t *px = (const uint8_t *)o->px;
            for (x = 0; x < CHUNK; x++) {    /* (past an edge: in again at the other) */
                int32_t p = ifloor((u[x] * IASP + 0.5f) * (float)FB_W), q = ifloor((v[x] + 0.5f) * (float)FB_H);
                if ((uint32_t)p >= FB_W) {
                    p %= (int32_t)FB_W;
                    p += p < 0 ? (int32_t)FB_W : 0;
                }
                if ((uint32_t)q >= FB_H) {
                    if (q == (int32_t)FB_H && v[x] < 0.5001f) {   /* just on the lower one, where hydra's y is 0: the
                                              * bottom row (a kaleid's points along its folds: the top one is a dotted X) */
                        q--;
                    } else {
                        q %= (int32_t)FB_H;
                        q += q < 0 ? (int32_t)FB_H : 0;
                    }
                }
                k = (uint32_t)q * FB_W;
                get(px + k, px + FB_N + k, (uint32_t)p, o->fl & F_RGB, c, x);
            }
            break;
        }
        case OP_COPY: {
            const uint8_t *px = (const uint8_t *)o->px + y * FB_W + x0;
            for (x = 0; x < CHUNK; x++)
                get(px, px + FB_N, x, o->fl & F_RGB, c, x);
            break;
        }
        case OP_CONST:
            for (k = 0; k < 4u; k++)
                if (k == 0u || (k == 3u ? o->fl & F_ALPHA : o->fl & F_RGB))
                    for (x = 0; x < CHUNK; x++)
                        c[k][x] = f[k];
            break;
        case OP_TABLE:
            for (x = 0; x < CHUNK; x++) {
                int32_t j;
                a = c[0][x];
                j = (int32_t)a;
                a -= (float)j;
                c[0][x] = o->t[0][j] + (o->t[0][j + 1] - o->t[0][j]) * a;
                if (o->fl & F_RGB) {
                    c[1][x] = o->t[1][j] + (o->t[1][j + 1] - o->t[1][j]) * a;
                    c[2][x] = o->t[2][j] + (o->t[2][j + 1] - o->t[2][j]) * a;
                }
                if (o->fl & F_ALPHA)
                    c[3][x] = o->t[3][j] + (o->t[3][j + 1] - o->t[3][j]) * a;
            }
            break;
        case OP_TONE: tone(o, c, CHUNK, o->fl); break;
        case OP_BLEND: {
            float *sr = ROW(core, o->s), *const s[4] = {sr, sr + NEXT(o->s), sr + 2u * NEXT(o->s), sr + 3u * NEXT(o->s)};
            op_blend(o, c, s);
            break;
        }
        default: {                           /* STORE */
            float (*sr)[CHUNK] = C[core][o->s];
            float *const s[4] = {sr[0], sr[1], sr[2], sr[3]};
            uint8_t *px = P.out + y * FB_W + x0;
            put(px, px + FB_N, s, o->fl & F_RGB);
            break;
        }
        }
    }
}

void lg_rows(uint32_t a, uint32_t b, uint32_t part, uint32_t n)   /* rows y in a..b-1 with y % n == part */
{
    uint32_t y;
    for (y = a + (part + n - a % n) % n; y < b; y += n) {
        half_row(y, 0, part & 1u);
        half_row(y, CHUNK, part & 1u);
    }
}
