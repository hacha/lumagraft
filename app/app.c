/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hacha */
/* Lumagraft: a video synthesizer played by building chains of small nodes. The engine (engine/chain.c) draws a chain;
 * this file is the chains' editing, the panel, and the picture's way to the screen and to a computer (a USB camera,
 * 320 x 180, MJPEG).
 *
 * Four buffers, o0..o3, each a chain with a picture of its own; any of them can be a source in any chain (its own: the
 * frame before). The screen shows the buffer being worked on, the camera the one sent out.
 *
 *   SELECT       the focus, along the chain, and past its last node to the end: an empty place (+). With SEL held: moves
 *                the focused node instead (a blend or modulate node with its branch)
 *   black keys   the first five choose a group: SOURCE, GEOMETRY, COLOR, BLEND, MODULATE. It stays chosen
 *   white keys   the group's kinds, one a key: tapped, that node goes in after the focus at once. A source takes the
 *                place of the source of the picture the focus is in; a blend or a modulate node brings a branch with it (a
 *                source of its own), and the focus goes to that source
 *   ALGORITHM    another kind for the focused node: goes along its group (a black key: another group that fits), OCT+
 *                takes it, OCT- or SELECT leaves the chain as it was (SELECT moves on)
 *   OCT+         an empty place (+) after the focused node. There ALGORITHM picks a new node (OCT+ takes it, OCT- closes
 *                the place), a white key puts its kind in at once. OCT+ held while ALGORITHM turns: let go, it is taken
 *   OCT-         the focused node out (a branch's source or the node that takes it: the whole branch)
 *   K1..K4       the focused node's knobs: a click is the last figure shown, turned faster a click goes further
 *   SEQ          the knob touched last as a list of values: the white keys are its steps 1..16, a step held and a knob
 *                turned sets that knob's value there. K1..K4 with no key held: fast, smooth, ease, offset. OCT+ / OCT- a
 *                step more / less; ALGORITHM another knob, after the last one the node itself: a white key has it on or
 *                off at that step (one past the end: on there, off up to it), K1 and K4 fast and offset. That is while
 *                the node is on: off by ARP or its key it stays off
 *   LFO          the same knob's LFO, on top of its list: FORM, RATE, and the two values it goes between, FROM and TO
 *                (kept as distances from the knob: turning that moves both). With SEL held FROM and TO go apart evenly
 *                around the knob. OCT-: none (FORM to OFF, the rest stays). ALGORITHM another knob
 *   HOME         back to the node's knobs
 *   ENV          the same knob's free key: OP1, OP2 or OP3 (the first three black keys), pressed there. While it is held
 *                the knob is as far from where its list and LFO have it as TO says (K4), let go it comes back in DECAY
 *                (K2). K1: the key too; OCT-: none.
 *                ALGORITHM another knob, after the last one the node itself: on only while its key is held
 *   ARP          the focused node off and on (not a source); one that takes a branch, all of that with it. Held longer: only
 *                as long as it is held
 *   FX           the page to play: OP1, OP2, OP3, and after them effects on what goes out to the camera, whatever chain it is
 *                (the screen shows it meanwhile, also when another buffer is worked on), on while the key is held.
 *                K1, K2: the one pressed last; ALGORITHM: them for another. FX again or HOME: back
 *   EDIT held    OCT-: undo, each buffer its own: the chain as it was before its last change, and what moves a knob (an LFO,
 *                a key, a list's steps) put there or taken away; the knobs stay as they are, and ARP is played like one.
 *                OCT+: redo, until another change. By itself EDIT does nothing, but for saying so
 *   PLAY         tapped in time: the tempo (it counts when let go); one tap: the beat starts here. Held: SELECT turns the
 *                tempo by 0.1, ALGORITHM by 1
 *                While a MIDI clock comes in (USB or the TRS jack) the beat and the tempo are its own, and the tempo has
 *                MIDI in front of it: a tap only says where the beat starts
 *   GLO, SAVE    the four slots a whole patch is kept in (the four chains, the buffer sent out, the tempo): ALGORITHM or
 *                white keys 1..4 choose one (SELECT too, here and on the other pages that are not about the chain), OCT+
 *                loads it, SAVE saves there, OCT- twice deletes it (any other button in between: no), HOME closes the
 *                page. On the row under them, NEW (white key 5), and on an empty slot OCT+ starts over from the first
 *                chains, in no slot (SAVE then opens the page at the empty one). After a load or NEW EDIT with OCT-
 *                goes back to the patch before it, until something is changed. The tempo stays as it is at both; the FM-1 starts with
 *                the slot used last, and its tempo
 *   GLO again    the second page, a knob each: what goes over the picture, on this screen alone, off, small or in full (K1
 *                the frame rate, in the corner above, or the rates along the edge; K2 the load, a bar in the corner below,
 *                or what the two cores' time goes into along the edge), and K4, whether MASTER is the picture's light, off
 *                or on. GLO goes back to the slots
 *   PRESETS      the buffer worked on
 *   REC          sends that buffer out to the camera
 *   MASTER       nothing, or, switched on (GLO's second page), the light of what goes out, down to black
 *
 * A frame: the buffers in use (the one shown, the one sent out, those they read), each: the lists and LFOs move the
 * knobs, the engine draws the rows (split between the two cores). Then, while a computer takes the camera, the JPEG in
 * rows. Between those parts the screen is fed: the picture (scaled 1.5 x, 240 x 135, in three bands of 45 rows) and the
 * panel under it, each part when the screen has taken the last one, so neither waits for the other; a picture's first
 * band when the panel's own refresh has just passed (pan_wait), the drawing and the JPEG going on meanwhile.
 *
 * Part of the unity build (device/unity.c, host/plat_host.c), after the platform: gfx.c and lcd.c are in scope. */
#include "lg.h"
#include "logo.h"
#include "fastmath.h"

/* -------------------------------------------------------------- the chains --- */
#define NSTEP 16u
typedef struct {
    uint16_t id;                             /* its own number (a random LFO's seed) */
    uint8_t type, off;
    int16_t p[LG_NP];                        /* the knobs, in their units (lg.h) */
    uint8_t lf[LG_NP], lr[LG_NP];            /* each knob's LFO: form (0 none), rate */
    int16_t le[2][LG_NP];                    /* its ends, FROM and TO, as far from the knob as they are */
    uint8_t len[LG_NP];                      /* each knob's list: its steps (0 none), how they go */
    uint8_t fast[LG_NP], smooth[LG_NP], ease[LG_NP], offset[LG_NP];
    int16_t step[LG_NP][NSTEP];              /* how far from the knob: turning it moves the whole list */
    int16_t to[LG_NP];                       /* how far from there a knob goes while its key is held (0: not chosen yet) */
    uint8_t decay[LG_NP];                    /* and how long it takes back, let go: decay_of, decay_set */
    uint8_t ky;                              /* the knobs' keys, two bits each: 0 none, 1..3 OP1, OP2, OP3 */
    uint8_t oky;                             /* the node's: while it is held, the node is the other way from `off` */
    uint8_t decay9;                          /* (bit k: knob k's decay's ninth; a byte more than one each would not fit; bit
                                              * 4 + k: its LFO's FROM and TO are chosen, be they both where the knob is) */
    uint8_t glen, gfast, goff;               /* the node's own list, on or off: its steps (0 none), fast, offset */
    uint16_t gate;                           /* bit i: on at step i */
    float cur[LG_NP];                        /* the knobs' glide */
    float ph[2];                             /* the engine's: its movement so far */
} node_t;
typedef struct {
    uint8_t n, focus;
    uint8_t ix[LG_MAX];                      /* its nodes: places in nodes[] */
} chain_t;
/* the chains and their undo steps hold places in one store: a node taken out waits there with its knobs as long as an
 * undo step still has it */
#define NNODES 112u                          /* (four whole chains: 96) */
static node_t nodes[NNODES];                 /* (not in the pool: the pictures fill that) */
static chain_t ch[LG_BUFS];
static uint32_t ed, sent;                    /* the buffer worked on; the one sent out */
static uint16_t next_id;
#define UNDO_N 12u
enum { ST_CHAIN, ST_LFO, ST_KEY, ST_LESS, ST_MORE };
typedef struct {
    chain_t c;                               /* as it was */
    uint8_t what, at, k, v;                  /* not the chain, but what moves knob k (LG_NP: the node) of nodes[at], as it was:
                                              * the LFO's form; the key (the node's: and `off` << 2); a list had a step more, */
    int16_t s;                               /* this one; or it was v long, and got longer */
} undo_t;
static undo_t undo[LG_BUFS][UNDO_N];
static uint32_t undo_w[LG_BUFS], undo_n[LG_BUFS], redo_n[LG_BUFS];   /* round undo[b]: the undo_n before place undo_w are
                                              * the steps back, the redo_n from there on those undone */
static uint8_t fresh[4];                     /* nodes made, not in a chain yet */
static uint32_t nfresh;

enum { LF_OFF, LF_SINE, LF_TRI, LF_RAMP, LF_SQUARE, LF_RANDOM, LF_DRIFT, LF_N };
static const char *const FORM_NAME[LF_N] = {"OFF", "SINE", "TRI", "RAMP", "SQUARE", "RANDOM", "DRIFT"};
/* a slot keeps a rate's and a fast's number, so new ones are at the end; .._ORDER: the knob's order, from its left */
#define NRATE 13u
static const char *const RATE_NAME[NRATE] = {"1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS", "8 BARS",
                                             "16 BARS", "6 BARS", "12 BARS", "24 BARS", "32 BARS"};
static const float RATE_BEATS[NRATE] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 24.0f, 48.0f, 96.0f,
                                        128.0f};
static const uint8_t RATE_ORDER[NRATE] = {0, 1, 2, 3, 4, 5, 6, 9, 7, 10, 8, 11, 12};
#define LR_FIRST 4u                          /* a bar */
#define NFAST 18u
#define FAST_1 5u
static const char *const FAST_NAME[NFAST] = {"1/8", "1/4", "1/3", "1/2", "3/4", "1", "1.5", "2", "3", "4", "6", "8", "16",
                                             "1/16", "1/32", "12", "24", "32"};
static const float FAST[NFAST] = {0.125f, 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 16.0f,
                                  0.0625f, 0.03125f, 12.0f, 24.0f, 32.0f};
static const uint8_t FAST_ORDER[NFAST] = {14, 13, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 12, 16, 17};
static uint32_t order_at(const uint8_t *o, uint32_t v)   /* v's place in one of those */
{
    uint32_t i = 0;
    while (o[i] != v)
        i++;
    return i;
}
enum { EA_LINEAR, EA_SIN, EA_IN, EA_OUT, EA_INOUT, EA_N };
static const char *const EASE_NAME[EA_N] = {"linear", "sin", "in", "out", "inOut"};
#define HUNDREDTH 100u                       /* smooth and offset go by hundredths */

/* The three free keys, OP1, OP2, OP3 (the first black ones, on the FX and ENV pages): what each moves is in the nodes */
#define NKEY 3u
static const char *const KEY_NAME[NKEY + 1u] = {"OFF", "OP1", "OP2", "OP3"};
#define DECAY_MAX 400u                       /* hundredths of a second */
#define DECAY_FIRST 20u
static uint32_t decay_of(const node_t *n, uint32_t k) { return n->decay[k] | ((uint32_t)n->decay9 >> k & 1u) << 8; }
static void decay_set(node_t *n, uint32_t k, uint32_t v)
{
    n->decay[k] = (uint8_t)v;
    n->decay9 = (uint8_t)((n->decay9 & ~(1u << k)) | (v >> 8 & 1u) << k);
}
static uint32_t ends_set(const node_t *n, uint32_t k) { return n->decay9 >> (4u + k) & 1u; }
static void ends_are_set(node_t *n, uint32_t k) { n->decay9 = (uint8_t)(n->decay9 | 16u << k); }
static uint32_t knob_key(const node_t *n, uint32_t k) { return (uint32_t)n->ky >> (2u * k) & 3u; }

static node_t *node_at(uint32_t i) { return &nodes[ch[ed].ix[i]]; }

static struct {                              /* ARP: that node is the other way while it is held; let go soon, it stays so */
    uint8_t on, at;                          /* (its place in nodes[], its number: another one there since is not it) */
    uint16_t id;
    uint32_t ms;                             /* the press */
} flip;
#define FLIP_MS 400u                         /* a longer press is a hold */
static int flipped(const node_t *n) { return flip.on && n == &nodes[flip.at] && n->id == flip.id; }

static void chain_copy(chain_t *d, const chain_t *s)
{
    uint32_t i;
    d->n = s->n;
    d->focus = s->focus;
    for (i = 0; i < LG_MAX; i++)
        d->ix[i] = s->ix[i];
}

static uint32_t node_new(uint32_t type)      /* its knobs where that kind starts */
{
    uint8_t used[NNODES];
    const lg_def_t *df = lg_def(type);
    node_t *d;
    uint32_t b, u, i, k, at;
    for (;;) {
        for (i = 0; i < NNODES; i++)
            used[i] = 0;
        for (b = 0; b < LG_BUFS; b++) {
            for (i = 0; i < ch[b].n; i++)
                used[ch[b].ix[i]] = 1;
            for (u = 0; u < undo_n[b] + redo_n[b]; u++) {
                const chain_t *c = &undo[b][(undo_w[b] + UNDO_N - undo_n[b] + u) % UNDO_N].c;
                for (i = 0; i < c->n; i++)
                    used[c->ix[i]] = 1;
            }
        }
        for (i = 0; i < nfresh; i++)
            used[fresh[i]] = 1;
        for (at = 0; at < NNODES && used[at]; at++)
            ;
        if (at < NNODES)
            break;
        for (b = 0, i = 0; i < LG_BUFS; i++)     /* full: the most steps lose one, the last to redo or the oldest */
            if (undo_n[i] + redo_n[i] > undo_n[b] + redo_n[b])
                b = i;
        if (redo_n[b]) {
            redo_n[b]--;
            continue;
        }
        if (!undo_n[b]) {
            at = 0;                          /* (cannot be: four whole chains leave room) */
            break;
        }
        undo_n[b]--;
    }
    if (nfresh < sizeof fresh)
        fresh[nfresh++] = (uint8_t)at;
    d = &nodes[at];
    d->id = ++next_id;
    d->type = (uint8_t)type;
    d->off = d->ky = d->oky = d->decay9 = 0;
    for (i = 0; i < LG_NP; i++) {
        d->p[i] = df->p[i].def;
        d->cur[i] = (float)d->p[i];
        d->lf[i] = LF_OFF;
        d->lr[i] = LR_FIRST;
        d->le[0][i] = d->le[1][i] = 0;
        d->len[i] = d->smooth[i] = d->ease[i] = d->offset[i] = 0;
        d->fast[i] = FAST_1;
        d->to[i] = 0;
        decay_set(d, i, DECAY_FIRST);
        for (k = 0; k < NSTEP; k++)
            d->step[i][k] = 0;
    }
    d->glen = d->goff = 0;
    d->gfast = FAST_1;
    d->gate = 0;
    d->ph[0] = d->ph[1] = 0.0f;
    return at;
}

/* the chain as pictures on a stack (lg.h) */
static uint32_t stack_at(const chain_t *c, uint32_t i, uint32_t *src)   /* after node i: how many pictures; the source of
                                                                         * the one on top. 0: not a chain */
{
    uint32_t st[LG_STACK], sp = 0, k;
    for (k = 0; k <= i; k++) {
        uint32_t t = nodes[c->ix[k]].type;
        if (LG_GROUP(t) == GR_SOURCE) {
            if (sp >= LG_STACK)
                return 0;
            st[sp++] = k;
        } else if (LG_BINARY(t)) {
            if (sp < 2u)
                return 0;
            sp--;
        } else if (!sp) {
            return 0;
        }
    }
    if (src)
        *src = st[sp - 1u];
    return sp;
}
static int chain_ok(const chain_t *c) { return c->n && c->n <= LG_MAX && c->focus < c->n && stack_at(c, c->n - 1u, 0) == 1u; }

static void block(const chain_t *c, uint32_t i, uint32_t *a, uint32_t *b)   /* what goes with node i when it moves or goes:
                                              * itself; a branch, its source to the node that takes it */
{
    uint32_t t = nodes[c->ix[i]].type, h, k;
    *a = *b = i;
    if (LG_BINARY(t)) {
        stack_at(c, i - 1u, a);
    } else if (LG_GROUP(t) == GR_SOURCE && i) {
        h = stack_at(c, i, 0);
        for (k = i + 1u; k < c->n && stack_at(c, k, 0) >= h; k++)
            ;
        *b = k;
    }
}

#define NODE_MAX (6u + 2u * LG_NP + 6u * LG_NP + (5u + 2u * NSTEP) * LG_NP + 4u * LG_NP + 5u)   /* a node packed
                                              * (patch_pack), at its longest */
#define PATCH_MAX 12032u                     /* a whole patch, as much as a slot takes: more than 96 nodes with all their
                                              * LFOs and some 200 full lists. One with more is not packed at all */
static struct {                              /* the patch as it was before a slot was loaded: undo's, until a change */
    uint8_t ok;
    int8_t slot;
    uint32_t len;
    uint8_t im[PATCH_MAX];
} back;
static struct {
    uint8_t moved;                           /* SEL held and the node moved: the newest undo step is that move's */
    uint8_t undos, redos, back;              /* what there was before that step (undo_n, redo_n, back.ok), */
    undo_t was;                              /* and in its place: all as it was, should the node come back to where it was */
} grab;
static void touched(void) { back.ok = grab.back = 0; }   /* (called by every change to a chain, a knob, a list, an LFO) */

#ifdef PLAT_HOST
static struct { int32_t steps; uint8_t anew; } tally;   /* for undo_check: undo steps made (less those dropped again, gone back);
                                              * the chains are others (a slot, NEW) */
#define TALLY(d) (tally.steps += (d))
#define TALLY_ANEW() (tally.anew = 1)
#else
#define TALLY(d) ((void)0)
#define TALLY_ANEW() ((void)0)
#endif

static void undo_none(uint32_t b)
{
    undo_n[b] = undo_w[b] = redo_n[b] = 0;
    TALLY_ANEW();
}
static void undo_push(void)
{
    TALLY(1);
    grab.moved = 0;
    touched();
    chain_copy(&undo[ed][undo_w[ed]].c, &ch[ed]);
    undo[ed][undo_w[ed]].what = ST_CHAIN;
    undo_w[ed] = (undo_w[ed] + 1u) % UNDO_N;
    if (undo_n[ed] < UNDO_N)
        undo_n[ed]++;
    redo_n[ed] = 0;
}
static void undo_mark(uint32_t what, uint32_t k, uint32_t v, int32_t was)   /* before a change to what moves knob k of the
                                              * focus's node (undo_t) */
{
    undo_t *u = &undo[ed][undo_w[ed]];
    undo_push();
    u->what = (uint8_t)what;
    u->at = ch[ed].ix[ch[ed].focus];
    u->k = (uint8_t)k;
    u->v = (uint8_t)v;
    u->s = (int16_t)was;
}
static void undo_drop(void)                  /* the last step was none */
{
    TALLY(-1);
    undo_n[ed]--;
    undo_w[ed] = (undo_w[ed] + UNDO_N - 1u) % UNDO_N;
}
static uint32_t undo_swap(int older)         /* what the step at undo_w has, and how that is now: each where the other was.
                                              * -> what it is about */
{
    undo_t *u = &undo[ed][undo_w[ed]];
    node_t *n = &nodes[u->at];
    uint32_t k = u->k, v = u->v;
    chain_t t;
    chain_copy(&t, &ch[ed]);
    chain_copy(&ch[ed], &u->c);
    chain_copy(&u->c, &t);
    if (u->what == ST_CHAIN)
        return ST_CHAIN;
    for (ch[ed].focus = 0; ch[ed].focus + 1u < ch[ed].n && ch[ed].ix[ch[ed].focus] != u->at; ch[ed].focus++)
        ;                                    /* (it is there: the chain is as it was then) */
    if (u->what == ST_LFO) {
        u->v = n->lf[k];
        n->lf[k] = (uint8_t)v;
    } else if (u->what == ST_KEY && k == LG_NP) {
        u->v = (uint8_t)(n->oky | n->off << 2);
        n->oky = v & 3u;
        n->off = (uint8_t)(v >> 2);
    } else if (u->what == ST_KEY) {
        u->v = (uint8_t)knob_key(n, k);
        n->ky = (uint8_t)((n->ky & ~(3u << (2u * k))) | v << (2u * k));
    } else if (u->what == ST_MORE) {
        uint8_t *len = k == LG_NP ? &n->glen : &n->len[k];
        u->v = *len;
        *len = (uint8_t)v;
    } else if (k == LG_NP) {
        uint32_t i = older ? n->glen++ : --n->glen, was = n->gate >> i & 1u;
        n->gate = (uint16_t)((n->gate & ~(1u << i)) | (uint32_t)(u->s != 0) << i);
        u->s = (int16_t)was;
    } else {
        uint32_t i = older ? n->len[k]++ : --n->len[k];
        int16_t was = n->step[k][i];
        n->step[k][i] = u->s;
        u->s = was;
    }
    return u->what;
}
static uint32_t undo_step(int older)         /* the last change back, or (0) the one that went back last on again; the nodes'
                                              * knobs stay as they are now. -> what it was about, + 1; 0: no such step */
{
    uint32_t what;
    grab.moved = 0;                          /* (SEL still held: its next move is a step of its own) */
    if (older ? !undo_n[ed] : !redo_n[ed])
        return 0;
    if (older) {
        undo_drop();
        what = undo_swap(1);
        redo_n[ed]++;
    } else {
        what = undo_swap(0);
        undo_w[ed] = (undo_w[ed] + 1u) % UNDO_N;
        undo_n[ed]++;
        redo_n[ed]--;
        TALLY(1);
    }
    return what + 1u;
}

static void chain_put(uint32_t at, uint32_t ix)   /* (room for it: the caller looked) */
{
    chain_t *c = &ch[ed];
    uint32_t i;
    for (i = c->n; i > at; i--)
        c->ix[i] = c->ix[i - 1u];
    c->ix[at] = (uint8_t)ix;
    c->n++;
}

enum { ADD_OK, ADD_FULL, ADD_DEEP };
static int chain_add(uint32_t type)          /* a key's node, at the focus (the top of this file says how) */
{
    chain_t *c = &ch[ed];
    uint32_t g = LG_GROUP(type), f = c->focus, s = 0, a, b = 0, l = 0, h = stack_at(c, f, &s);
    if (g == GR_SOURCE) {
        if (nodes[c->ix[s]].type != type) {
            undo_push();
            c->ix[s] = (uint8_t)node_new(type);
        }
        c->focus = (uint8_t)s;
        nfresh = 0;
        return ADD_OK;
    }
    if (!LG_BINARY(type)) {
        if (c->n >= LG_MAX)
            return ADD_FULL;
        undo_push();
        chain_put(f + 1u, node_new(type));
        c->focus++;
        nfresh = 0;
        return ADD_OK;
    }
    if (c->n + 2u + (type == ND_LAYER) > LG_MAX)
        return ADD_FULL;
    if (h >= LG_STACK)
        return ADD_DEEP;
    undo_push();
    a = node_new(g == GR_MODULATE ? ND_NOISE : type == ND_LAYER || type == ND_MASK ? ND_SHAPE : ND_OSC);
    if (nodes[a].type != ND_SHAPE) {         /* in a branch both start coarser than by themselves: noise at 10 breaks the
                                                picture up, an osc at 60 is the same stripes again and can cancel out */
        nodes[a].p[0] = nodes[a].type == ND_NOISE ? 30 : 400;   /* scale 3.0, freq 40.0 */
        nodes[a].cur[0] = (float)nodes[a].p[0];
    }
    if (type == ND_LAYER)                    /* a layer needs something to see through */
        l = node_new(ND_LUMA);
    b = node_new(type);
    chain_put(f + 1u, a);
    if (type == ND_LAYER)
        chain_put(f + 2u, l);
    chain_put(f + 2u + (type == ND_LAYER), b);
    c->focus++;
    nfresh = 0;
    return ADD_OK;
}

static void chain_retype(uint32_t type)      /* the focused node */
{
    chain_t *c = &ch[ed];
    if (nodes[c->ix[c->focus]].type == type)
        return;
    undo_push();
    c->ix[c->focus] = (uint8_t)node_new(type);
    nfresh = 0;
}

static int chain_delete(void)                /* 0: the chain's source stays */
{
    chain_t *c = &ch[ed];
    uint32_t a, b, i;
    if (!c->focus)
        return 0;
    undo_push();
    block(c, c->focus, &a, &b);
    for (i = b + 1u; i < c->n; i++)
        c->ix[a + i - b - 1u] = c->ix[i];
    c->n = (uint8_t)(c->n - (b - a + 1u));
    c->focus = (uint8_t)(a - 1u);
    return 1;
}

static int chain_move(int32_t d)             /* the focused node one place on (d 1) or back (-1): 0 = no further */
{
    chain_t t;
    uint32_t a, b, i, x;
    chain_copy(&t, &ch[ed]);
    if (!t.focus)
        return 0;
    block(&t, t.focus, &a, &b);
    do {                                     /* (past a place where the branches would go too deep) */
        if (d > 0) {
            if (b + 1u >= t.n)
                return 0;
            x = t.ix[++b];
            for (i = b; i > a; i--)
                t.ix[i] = t.ix[i - 1u];
            t.ix[a++] = (uint8_t)x;
            t.focus++;
        } else {
            if (a <= 1u)
                return 0;
            x = t.ix[--a];
            for (i = a; i < b; i++)
                t.ix[i] = t.ix[i + 1u];
            t.ix[b--] = (uint8_t)x;
            t.focus--;
        }
    } while (!chain_ok(&t));
    if (!grab.moved) {
        uint32_t back_ok = back.ok;
        grab.was = undo[ed][undo_w[ed]];
        grab.undos = (uint8_t)undo_n[ed];
        grab.redos = (uint8_t)redo_n[ed];
        undo_push();
        grab.back = (uint8_t)back_ok;
        grab.moved = 1;
    }
    chain_copy(&ch[ed], &t);
    return 1;
}

static void chains_first(void)               /* o0: bent waves. The others: something to see, and to bend with */
{
    static const uint8_t FIRST[LG_BUFS] = {ND_OSC, ND_NOISE, ND_SHAPE, ND_VORONOI};
    for (ed = 0; ed < LG_BUFS; ed++) {
        ch[ed].n = 0;
        chain_put(0, node_new(FIRST[ed]));
        ch[ed].focus = 0;
        nfresh = 0;
    }
    ed = 0;
    chain_add(ND_MODULATE);
    ch[0].focus = 0;
    undo_none(0);
    node_at(0)->p[0] = 200;                  /* osc(20, 0.1, 0.8) */
    node_at(0)->p[2] = 80;
    node_at(1)->p[0] = 29;                   /* noise(2.9), modulate(0.2) */
    node_at(2)->p[0] = 20;
}

/* ---------------------------------------------------- the beat, the movement --- */
static uint32_t bpm10 = 1200u;
#define BEATS 24576                          /* the beat goes round there: whole cycles of every LFO (3 x 2^13) */
static float beat;
static int32_t lap;                          /* how often it has gone round since it was last begun: a list of five steps, or
                                              * seven, does not come out even there (list_x) */
static float beat_rest;                      /* to the next picture's step: what the last ones' were more than `beat` could
                                              * take (an hour on, a float is so coarse that the tempo would be half a BPM off);
                                              * less what was gone of it when the beat was set anew */
static float beat_cut;                       /* that, since the last picture */
static float beat_off;                       /* while a buffer is drawn whose time is changed (RUSH, REVERSE): how far its
                                              * beat is from it (their sum: 0 .. BEATS, as the beat itself). Else 0 */
static int32_t lap_off;                      /* and its lap */
static struct {
    uint32_t last, n, iv[4];
    uint8_t any;
} tap;

/* A MIDI clock (F8, 24 a beat, from USB or the TRS jack) carries the beat along: while one comes in, the beat is how many
 * of them there have been, and between two of them as far as the time since says. So it never drifts from the one who
 * sends them, however long. After a start (FA) the next one is beat 0; without one the beat goes on from where it was,
 * and a tap of PLAY says where it starts. Stop (FC) stops nothing here, and when no more come the last tempo goes on.
 *
 * They come a little early and late: `at` and `per`, when the last one was due and how far apart they are, are the line
 * through the ones so far, from CK_N of them on through about the last CK_N (the first few find it in no time, the many
 * hold it still). One that is half a gap or more off is counted, but not believed: a beat of those, and the line starts
 * anew. */
#define CK_N 48u
#define CK_WRAP (BEATS * 24u)                /* (the beat goes round there) */
#define CK_GAP(b10) (600.0f * 1e6f * (float)PLAT_TICKS_PER_US / 24.0f / (b10))   /* ticks between two, at that tempo (in
                                              * tenths) */
#define CK_LOST 500u                         /* ms without one: no more come */
#define CK_SHOW 96u                          /* the tempo shown is the line's mean over so many of them */
static struct {
    uint8_t on;                              /* they come */
    uint8_t port;                            /* from there: another port's are left out meanwhile */
    uint8_t start;                           /* a start came from that port + 1, its first one not yet */
    uint8_t snap;                            /* the beat has just been put at 0: the next picture takes it as it is */
    uint8_t n;                               /* how many the line goes through, up to CK_N */
    int32_t bad;                             /* how many in a row were off it; below 0: so many more may be (held up) */
    uint32_t held;                           /* the longest the flash's writing took, in ms (the console's: read, it is 0) */
    uint32_t pos;                            /* the last one's number: 24 times its beat */
    uint32_t at, came;                       /* when it was due, when it came, in ticks */
    float per;                               /* ticks between two, by the line */
    float gap;                               /* the same, as it is used (the line's, once it has a few) */
    uint32_t ms;                             /* when the last one was taken */
    uint32_t beat_t;                         /* when `beat` was set, in ticks */
    float off;                               /* the line's tempo less the one shown, added up over `noff` of `mean` */
    uint8_t noff, mean;
} ck;

static uint32_t ck_now(void)                 /* (the host: its simulated time) */
{
#ifdef PLAT_HOST
    return plat_ms() * 1000u * PLAT_TICKS_PER_US;
#else
    return plat_ticks24();
#endif
}

static float beat_wrap(float b) { return b < 0.0f ? b + (float)BEATS : b >= (float)BEATS ? b - (float)BEATS : b; }

static float beat_gone(void)                 /* beats since `beat` was set: by the last picture, or beat_set */
{
    return (float)(int32_t)(ck_now() - ck.beat_t) / (24.0f * CK_GAP((float)bpm10));
}

static float beat_now(void) { return beat_wrap(beat + beat_gone()); }   /* the beat at this moment */

static float ck_beat(uint32_t now)           /* the beat by the clock */
{
    float x = (float)(int32_t)(now - ck.at) / ck.gap, late = (float)(now - ck.came) / ck.gap;
    x = x < -1.0f ? -1.0f : x > 2.0f ? 2.0f : x;   /* (the count is what holds, also while the line is off) */
    if (late > 2.0f)                         /* (they stopped, it seems: on without them) */
        x = late;
    return ((float)ck.pos + x) * (1.0f / 24.0f);
}

static float ck_beats(float dt, uint32_t now)   /* a picture dt after the last one: how many beats on. At the clock's tempo,
                                              * a quarter of what it is off by on top; never back */
{
    float own = dt * 1e6f * (float)PLAT_TICKS_PER_US / (24.0f * ck.gap) + beat_rest, off = ck_beat(now) - (beat + own);
    if (off < -0.5f * (float)BEATS)
        off += (float)BEATS;
    if (off > 0.5f * (float)BEATS)
        off -= (float)BEATS;
    own += ck.snap ? off : 0.25f * off;
    ck.snap = 0;
    return own < 0.0f ? 0.0f : own;
}

static int ck_line(uint32_t t)               /* one that came at t: the line; 1 = its tempo can be shown */
{
    float e, m = (float)ck.n;
    if (ck.n < 2u) {
        if (ck.n)
            ck.per = (float)(t - ck.at);
        ck.at = t;
        ck.bad = 0;
    } else {
        ck.at += (uint32_t)(ck.per + 0.5f);
        e = (float)(int32_t)(t - ck.at);
        if (ck.n > 6u && (e < 0.0f ? -e : e) > 0.5f * ck.per) {
            if (++ck.bad < 24)
                return 0;
            ck.at = t;
            ck.n = 0;
        } else {
            ck.bad = 0;
            ck.at += (uint32_t)(int32_t)(e * 2.0f * (2.0f * m + 1.0f) / ((m + 1.0f) * (m + 2.0f)));
            ck.per += e * 6.0f / ((m + 1.0f) * (m + 2.0f));
        }
    }
    if (ck.per < CK_GAP(4000.0f))
        ck.per = CK_GAP(4000.0f);
    if (ck.per > CK_GAP(200.0f))
        ck.per = CK_GAP(200.0f);
    if (ck.n < CK_N)
        ck.n++;
    if (ck.n >= 8u)
        ck.gap = ck.per;
    return ck.n >= 24u;
}

static int ck_show(void)                     /* the line's tempo into the one shown (bpm10): -> 1 it is another. The line
                                              * wanders by a tenth when they come early and late: so by its mean, over a beat
                                              * at first, then longer; half a BPM off and more: at once */
{
    float d = CK_GAP(1.0f) / ck.per - (float)bpm10;
    int far = d > 5.0f || d < -5.0f;
    ck.off += d;
    if (++ck.noff < ck.mean && !far)
        return 0;
    if (!far)
        d = ck.off / (float)ck.noff;
    ck.mean = far ? 24u : ck.mean < CK_SHOW ? (uint8_t)(2u * ck.mean) : (uint8_t)CK_SHOW;
    ck.off = 0.0f;
    ck.noff = 0;
    if (d <= 0.7f && d >= -0.7f)             /* (not to and fro between two) */
        return 0;
    bpm10 = (uint32_t)((float)bpm10 + d + 0.5f);
    return 1;
}

static uint32_t ck_poll(void)                /* what came in by MIDI: -> 1 the tempo is another, 2 the clock came or went */
{
    uint32_t pkt, did = 0, st, t;
    int port;
    while (plat_midi_in(&pkt, &port)) {      /* (whatever else comes in: nothing yet) */
        st = pkt >> 8 & 0xFFu;
        if (ck.on && port != ck.port)
            continue;
        if (st == 0xFAu)
            ck.start = (uint8_t)(port + 1);
        if (st != 0xF8u)
            continue;
#ifdef PLAT_HOST
        t = ck_now();
#else
        t = plat_midi_in_t24();              /* as it landed (fm1.toml midi_stamp) */
#endif
        if (!ck.on) {
            ck.on = 1;
            ck.port = (uint8_t)port;
            ck.n = ck.snap = 0;
            ck.per = ck.gap = CK_GAP((float)bpm10);
            ck.off = 0.0f;
            ck.noff = 0;
            ck.mean = 24u;
            ck.pos = (uint32_t)(beat_now() * 24.0f + 0.5f) % CK_WRAP;
            did |= 2u;
        } else {
            ck.pos = (ck.pos + 1u) % CK_WRAP;
        }
        if (ck.start == port + 1) {
            ck.pos = 0;
            beat = 0.0f;
            lap = 0;
            ck.beat_t = t;
            ck.snap = 1;
        }
        ck.start = 0;
        if (ck.n < 3u && (float)(t - ck.came) < 0.5f * CK_GAP(4000.0f))   /* (the first ones all at once: a computer
                                              * that had sent nothing for a while held them back (a Mac: 7, for a
                                              * seventh of a second). The line from the last of them on) */
            ck.n = 0;
        ck.came = t;
        ck.ms = plat_ms();
        if (ck_line(t) && ck_show())
            did |= 1u;
    }
    if (ck.on && plat_ms() - ck.ms > CK_LOST) {
        ck.on = 0;
        did |= 2u;
    }
    return did;
}

static void beat_set(float to, int anew)     /* it is that beat at this moment: the next picture's step only from here on.
                                              * anew: counted from here, not the one it was about to be anyway */
{
    float gone = beat_gone();
    beat_rest -= gone;
    beat_cut += gone;
    to = beat_wrap(to);
    lap = anew ? 0 : lap + (beat - to > 0.5f * (float)BEATS);
    beat = to;
    ck.beat_t = ck_now();
}

static void ck_tap(uint32_t t)               /* PLAY, pressed at t, with a clock: the beat starts there, by whole clocks; the
                                              * next ones, in time: it is a beat there */
{
    float at = beat_now() - (float)(plat_ms() - t) * (float)bpm10 * (1.0f / 600000.0f);
    float to;
    int anew = !tap.any || t - tap.last >= 2000u;
    int32_t by;
    to = anew ? 0.0f : fm_floorf(at + 0.5f);
    by = (int32_t)fm_floorf((to - at) * 24.0f + 0.5f);
    tap.any = 1;
    tap.last = t;
    tap.n = 0;
    ck.pos = (uint32_t)((int32_t)(ck.pos + CK_WRAP) + by) % CK_WRAP;
    at = beat_now() + (float)by * (1.0f / 24.0f);
    beat_set(at < to ? to : at, anew);             /* (up to half a clock before it: already there, the clock catches up) */
}

static void tap_beat(uint32_t t)             /* PLAY, pressed at t: in time, the tempo from the last four gaps; the first, a new bar */
{
    uint32_t iv = t - tap.last, i, n, sum = 0;
    if (ck.on) {
        ck_tap(t);
        return;
    }
    tap.last = t;
    if (!tap.any || iv < 150u || iv >= 2000u) {
        tap.any = 1;
        tap.n = 0;
        beat_set((float)(plat_ms() - t) * (float)bpm10 * (1.0f / 600000.0f), 1);
        return;
    }
    tap.iv[tap.n & 3u] = iv;
    tap.n++;
    n = tap.n < 4u ? tap.n : 4u;
    for (i = 0; i < n; i++)
        sum += tap.iv[i];
    bpm10 = (uint32_t)clamp((int32_t)(600000u * n / sum), 400, 2400);
    beat_set((float)(tap.n & 1023u)          /* (each tap a beat since the first) */
             + (float)(plat_ms() - t) * (float)bpm10 * (1.0f / 600000.0f), 1);
}

/* the presses, from the 1 kHz tick: a pass of the main loop can take a picture's time, a quick press less */
#define TAP_MS 600u                          /* PLAY held longer than this: not a tap */
static struct {
    volatile uint32_t btn_down, key_down;    /* pressed since the main loop last took them */
    volatile uint32_t btn_held, key_held;    /* down at any moment since then (a knob turned, then let go: held) */
    volatile uint32_t play_ms;               /* PLAY's press: when */
    volatile uint8_t play_up;                /* PLAY let go: 1 in time for a tap, 2 later */
    volatile uint32_t tap_ms;                /* (that press) */
    uint32_t btn, keys;
} edge;

void app_tick(void)
{
    uint32_t b = plat_buttons(), k = plat_keys(), down = b & ~edge.btn;
    if (down >> B_PLAY & 1u)
        edge.play_ms = plat_ms();
    if (edge.btn >> B_PLAY & 1u && !(b >> B_PLAY & 1u)) {
        edge.tap_ms = edge.play_ms;
        edge.play_up = plat_ms() - edge.play_ms <= TAP_MS ? 1u : 2u;
    }
    edge.btn_down |= down;
    edge.key_down |= k & ~edge.keys;
    edge.btn_held |= b;
    edge.key_held |= k;
    edge.btn = b;
    edge.keys = k;
}

static float lfo_rand(int32_t n, uint32_t seed)   /* -1..1, the same for the same cycle */
{
    uint32_t x = (uint32_t)n * 0x9E3779B1u ^ seed * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return (float)(x & 0xFFFFu) * (1.0f / 32767.5f) - 1.0f;
}

static float lfo_wave(uint32_t form, float cyc, uint32_t seed, int32_t all)   /* cyc in cycles, 0 or more; after `all` of
                                              * them the first again -> -1..1 */
{
    int32_t n = (int32_t)cyc;
    float t = cyc - (float)n, a;
    switch (form) {
    case LF_SINE: return fm_sin_turns(t);
    case LF_TRI: return t < 0.25f ? 4.0f * t : t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f;
    case LF_RAMP: return 2.0f * t - 1.0f;
    case LF_SQUARE: return t < 0.5f ? 1.0f : -1.0f;
    case LF_RANDOM: return lfo_rand(n % all, seed);
    case LF_DRIFT:
        a = lfo_rand(n % all, seed);
        return a + (lfo_rand((n + 1) % all, seed) - a) * t * t * (3.0f - 2.0f * t);
    default: return 0.0f;
    }
}

static float ease_at(uint32_t e, float t)
{
    float u = 1.0f - t;
    switch (e) {
    case EA_SIN: return 0.5f - 0.5f * fm_sin_turns(t * 0.5f + 0.25f);
    case EA_IN: return t * t * t;
    case EA_OUT: return 1.0f - u * u * u;
    case EA_INOUT: return t < 0.5f ? 4.0f * t * t * t : 1.0f - 4.0f * u * u * u;
    default: return t;
    }
}

static float list_x(uint32_t len, uint32_t fast, float by)   /* where in its steps a list is now, `by` steps on */
{
    int32_t l = (int32_t)len, on = (int32_t)((float)BEATS * FAST[fast] + 0.5f) % l * ((lap + lap_off) % l) % l;
    float n = (float)len, x = (beat + beat_off) * FAST[fast] + by + (float)on;   /* (on: what the laps so far leave) */
    if (x < 0.0f)
        x += n;
    return x - n * (float)(int32_t)(x / n);
}

static uint32_t step_now(uint32_t len, uint32_t fast, uint32_t offset)   /* the step a list is at */
{
    uint32_t i = (uint32_t)list_x(len, fast, (float)offset * (1.0f / (float)HUNDREDTH));
    return i < len ? i : 0u;                 /* (rounding) */
}
static uint32_t gate_at(const node_t *n) { return step_now(n->glen, n->gfast, n->goff); }   /* the node's own */

/* knob k's list now, as far from the knob as it is: a value a beat (fast: more), each one's change to the next spread
 * over `smooth` of it, half before and half after it is due (step_now) */
static float list_at(const node_t *n, uint32_t k)
{
    float sm = (float)n->smooth[k] * (1.0f / (float)HUNDREDTH), x = (float)n->offset[k] * (1.0f / (float)HUNDREDTH), t, a, b;
    uint32_t i;
    if (n->smooth[k])                        /* (not hydra's - 0.5 smooth: that is early by what smooth is short of 1) */
        x += 0.5f * sm - 1.0f;
    x = list_x(n->len[k], n->fast[k], x);
    i = (uint32_t)x;
    if (i >= n->len[k])                      /* (rounding) */
        i = 0;
    a = (float)n->step[k][i];
    if (!n->smooth[k])
        return a;
    b = (float)n->step[k][(i + 1u) % n->len[k]];
    t = (x - (float)i) / sm;
    t = t < 1.0f ? t : 1.0f;
    return a + (b - a) * ease_at(n->ease[k], t);
}

/* ------------------------------------------------------------------- slots --- */
/* A patch in bytes: the buffer worked on, the one sent out, the tempo (tenths, low byte first), then each chain: its
 * length, its focus, its nodes: kind, a byte of bits (0: off, 1..2: its key, 3: its knobs have keys, 4: its own list),
 * id (low byte first), the knobs it has (two bytes each, in units), a byte of bits (0..3: that knob has an LFO, 4..7: a
 * list), then those: form, rate, FROM, TO (two bytes each); length, fast, smooth, ease, offset and the steps (a byte up
 * to 63 units from the knob, else two); the knobs' keys (a byte, as in the node) and those knobs' TO (two bytes, how
 * far) and DECAY (two bytes); its own list: length, fast, offset, a bit a step (two bytes). The kinds' numbers, the
 * knobs' units and the orders of the forms, rates, fasts and eases are in the slots: new ones go at an end, or SLOT_VER
 * goes up. Version 7 had DECAY in fiftieths of a second, a byte. Version 6 had an attack and a release for each key
 * (after the tempo, hundredths of a second, two bytes each) and no DECAY, and TO was the value itself. Version 5 had no
 * keys, version 4 had one kind more (kind_now), version 3 smooth and offset in twentieths too, version 2 some knobs in
 * other units. Version 1 had places 0..127: all four knobs a byte each,
 * depth for FROM and TO, a byte a step */
static uint8_t *put16(uint8_t *p, int32_t v)
{
    *p++ = (uint8_t)v;
    *p++ = (uint8_t)((uint32_t)v >> 8);
    return p;
}
static int32_t get16(const uint8_t *s) { return (int16_t)(uint16_t)(s[0] | (uint32_t)s[1] << 8); }

static uint32_t patch_pack(uint8_t *o)       /* 0: too much for a slot */
{
    uint8_t *p = o;
    uint32_t b, i, k, j;
    *p++ = (uint8_t)ed;
    *p++ = (uint8_t)sent;
    *p++ = (uint8_t)bpm10;
    *p++ = (uint8_t)(bpm10 >> 8);
    for (b = 0; b < LG_BUFS; b++) {
        *p++ = ch[b].n;
        *p++ = ch[b].focus;
        for (i = 0; i < ch[b].n; i++) {
            const node_t *n = &nodes[ch[b].ix[i]];
            uint32_t own = n->glen || n->gfast != FAST_1 || n->goff;
            uint8_t *bits;
            if ((uint32_t)(p - o) + NODE_MAX + 2u * LG_BUFS > PATCH_MAX)
                return 0;
            *p++ = n->type;
            *p++ = (uint8_t)(n->off | n->oky << 1 | (n->ky != 0u) << 3 | own << 4);
            *p++ = (uint8_t)n->id;
            *p++ = (uint8_t)(n->id >> 8);
            for (k = 0; k < LG_NP; k++)
                if (lg_def(n->type)->p[k].kind != PK_NONE)
                    p = put16(p, n->p[k]);
            bits = p++;
            *bits = 0;
            for (k = 0; k < LG_NP; k++) {
                if (n->lf[k] || n->lr[k] != LR_FIRST || ends_set(n, k)) {
                    *bits |= (uint8_t)(1u << k);
                    *p++ = n->lf[k];
                    *p++ = n->lr[k];
                    p = put16(p, n->le[0][k]);
                    p = put16(p, n->le[1][k]);
                }
                if (n->len[k] || n->fast[k] != FAST_1 || n->smooth[k] || n->ease[k] || n->offset[k]) {
                    *bits |= (uint8_t)(16u << k);
                    *p++ = n->len[k];
                    *p++ = n->fast[k];
                    *p++ = n->smooth[k];
                    *p++ = n->ease[k];
                    *p++ = n->offset[k];
                    for (j = 0; j < n->len[k]; j++) {
                        int32_t v = n->step[k][j];
                        uint32_t z = v < 0 ? ((uint32_t)-v << 1) - 1u : (uint32_t)v << 1;
                        if (z >= 128u) {     /* (15 bits: no knob is wider) */
                            *p++ = (uint8_t)(128u | z >> 8);
                            *p++ = (uint8_t)z;
                        } else {
                            *p++ = (uint8_t)z;
                        }
                    }
                }
            }
            if (n->ky)
                *p++ = n->ky;
            for (k = 0; k < LG_NP; k++)
                if (knob_key(n, k)) {
                    p = put16(p, n->to[k]);
                    p = put16(p, (int32_t)decay_of(n, k));
                }
            if (own) {
                *p++ = n->glen;
                *p++ = n->gfast;
                *p++ = n->goff;
                p = put16(p, n->gate);
            }
        }
    }
    return (uint32_t)(p - o);
}

#define V1_MAX(q) ((q)->kind == PK_NONE ? 0 : (q)->kind >= PK_INT ? (q)->hi - (q)->lo : 127)   /* version 1's last place */
static int32_t v1_place(const lg_param_t *q, float at) { return lg_from_v1(q, fm_clampf(at, 0.0f, (float)V1_MAX(q))); }

static int32_t v2_units(const lg_param_t *q, int32_t v)   /* version 2's units, to the nearest of today's */
{
    int32_t half = v < 0 ? -(q->per2 / 2) : q->per2 / 2;
    return (v * q->per + half) / q->per2;
}

/* Up to version 4 GEOMETRY's third kind was aspect, one knob: ratio, the picture that much flatter. It is read as a scale,
 * its yMult one over that (the knob, its list, its LFO); the kinds after it have moved up a place */
#define V4_ASPECT 0x12u
static const lg_def_t ASPECT = {"", "", {{"", PK_OCT, 100, 20, 500, 56, 100, 2.0113f, 0}}};
static uint32_t kind_now(uint32_t type, uint32_t ver)
{
    return ver < 5u && type >= V4_ASPECT && type <= 0x18u ? type - 1u : type;
}
static int32_t one_over(int32_t ratio)       /* hundredths */
{
    ratio = clamp(ratio, 20, 500);
    return clamp((10000 + ratio / 2) / ratio, 25, 400);
}
static void aspect_now(node_t *n)            /* read as an aspect: its first knob is scale's third */
{
    int32_t r = n->p[0], v = one_over(r);
    uint32_t j;
    n->p[0] = n->p[1] = 100;
    n->p[2] = (int16_t)v;
    n->cur[0] = n->cur[1] = 100.0f;
    n->cur[2] = (float)v;
    n->lf[2] = n->lf[0];
    n->lr[2] = n->lr[0];
    n->lf[0] = LF_OFF;
    n->lr[0] = LR_FIRST;
    if (ends_set(n, 0))
        ends_are_set(n, 2);
    n->decay9 &= (uint8_t)~16u;
    for (j = 0; j < 2u; j++) {
        n->le[j][2] = (int16_t)(one_over(r + n->le[j][0]) - v);
        n->le[j][0] = 0;
    }
    for (j = 0; j < NSTEP; j++) {
        n->step[2][j] = (int16_t)(j < n->len[0] ? one_over(r + n->step[0][j]) - v : 0);
        n->step[0][j] = 0;
    }
    n->len[2] = n->len[0];
    n->fast[2] = n->fast[0];
    n->smooth[2] = n->smooth[0];
    n->ease[2] = n->ease[0];
    n->offset[2] = n->offset[0];
    n->len[0] = n->smooth[0] = n->ease[0] = n->offset[0] = 0;
    n->fast[0] = FAST_1;
}

static int patch_unpack(const uint8_t *s, uint32_t len, uint32_t ver)   /* into the chains, their undo emptied; the tempo stays. 0: not a
                                              * patch (every value looked at: they index tables), the chains in pieces */
{
    const uint8_t *e = s + len;
    uint32_t b, i, k, j, at = 0;
    int32_t v6[NKEY] = {0};                  /* (the keys' releases) */
    if (len < 4u || s[0] >= LG_BUFS || s[1] >= LG_BUFS)
        return 0;
    ed = s[0];
    sent = s[1];
    s += 4;
    if (ver == 6u) {
        if (e - s < (int32_t)(4u * NKEY))
            return 0;
        for (k = 0; k < 2u * NKEY; k++, s += 2) {
            int32_t v = get16(s);
            if (v < 0 || v > 400)
                return 0;
            if (k & 1u)
                v6[k / 2u] = v;
        }
    }
    nfresh = 0;
    grab.moved = 0;
    for (b = 0; b < LG_BUFS; b++) {
        undo_none(b);
        if (e - s < 2 || !s[0] || s[0] > LG_MAX || s[1] >= s[0])
            return 0;
        ch[b].n = s[0];
        ch[b].focus = s[1];
        s += 2;
        for (i = 0; i < ch[b].n; i++) {
            node_t *n = &nodes[at];
            const lg_def_t *d;
            uint32_t bits, type, how;
            int aspect;
            int32_t old[LG_NP] = {0};        /* (the knobs as saved: version 1's places, version 2's units) */
            if (e - s < 5)
                return 0;
            type = kind_now(s[0], ver);
            aspect = ver < 5u && s[0] == V4_ASPECT;
            if (LG_GROUP(type) >= GR_N || (type & 15u) >= lg_group_n(LG_GROUP(type)))
                return 0;
            d = aspect ? &ASPECT : lg_def(type);
            n->type = (uint8_t)type;
            how = s[1];
            if (how > (ver < 6u ? 1u : ver < 8u ? 15u : 31u))
                return 0;
            n->off = how & 1u;
            n->oky = (uint8_t)(how >> 1 & 3u);
            if (how >> 1 & 11u && LG_GROUP(type) == GR_SOURCE)   /* (its key, its own list) */
                return 0;
            n->id = (uint16_t)(s[2] | s[3] << 8);
            if (n->id > next_id)
                next_id = n->id;
            s += 4;
            for (k = 0; k < LG_NP; k++) {
                const lg_param_t *q = &d->p[k];
                int32_t v = 0;
                if (ver == 1u) {
                    if (e - s < 1 || s[0] > V1_MAX(q))
                        return 0;
                    old[k] = *s++;
                    if (q->kind != PK_NONE)
                        v = lg_from_v1(q, (float)old[k]);
                } else if (q->kind != PK_NONE) {
                    if (e - s < 2)
                        return 0;
                    v = get16(s);
                    s += 2;
                    old[k] = v;
                    if (ver == 2u)
                        v = v2_units(q, v);
                    if (v < q->lo || v > q->hi)
                        return 0;
                }
                n->p[k] = (int16_t)v;
                n->cur[k] = (float)v;
            }
            if (e - s < 1)
                return 0;
            bits = *s++;
            n->decay9 = 0;
            for (k = 0; k < LG_NP; k++) {
                const lg_param_t *q = &d->p[k];
                n->lf[k] = LF_OFF;
                n->lr[k] = LR_FIRST;
                n->le[0][k] = n->le[1][k] = 0;
                n->len[k] = n->smooth[k] = n->ease[k] = n->offset[k] = 0;
                n->fast[k] = FAST_1;
                for (j = 0; j < NSTEP; j++)
                    n->step[k][j] = 0;
                if ((bits >> k | bits >> (k + 4u)) & 1u && q->kind == PK_NONE)
                    return 0;
                if (bits >> k & 1u) {
                    if (e - s < (ver == 1u ? 3 : 6) || s[0] >= LF_N || s[1] >= NRATE)
                        return 0;
                    n->lf[k] = s[0];
                    n->lr[k] = s[1];
                    if (ver == 1u) {         /* a depth: that far to both sides, at most half the knob */
                        float w = (float)s[2] * (float)V1_MAX(q) * (0.5f / 127.0f);
                        if (s[2] > 127u)
                            return 0;
                        if (n->lf[k]) {
                            n->le[0][k] = (int16_t)(v1_place(q, (float)old[k] - w) - n->p[k]);
                            n->le[1][k] = (int16_t)(v1_place(q, (float)old[k] + w) - n->p[k]);
                        }
                        s += 3;
                    } else {
                        for (j = 0; j < 2u; j++) {
                            int32_t v = get16(s + 2u + 2u * j);
                            n->le[j][k] = (int16_t)(ver == 2u ? v2_units(q, old[k] + v) - n->p[k] : v);
                        }
                        s += 6;
                    }
                    if (n->lf[k] || n->le[0][k] || n->le[1][k] || (ver > 7u && n->lr[k] == LR_FIRST))
                        ends_are_set(n, k);  /* (the last: else it would not have been saved) */
                }
                if (bits >> (k + 4u) & 1u) {
                    uint32_t per = ver < 4u ? 5u : 1u;   /* (they were twentieths) */
                    if (e - s < 5 || s[0] > NSTEP || s[1] >= NFAST || s[2] * per > HUNDREDTH || s[3] >= EA_N
                        || s[4] * per >= HUNDREDTH)
                        return 0;
                    n->len[k] = s[0];
                    n->fast[k] = s[1];
                    n->smooth[k] = (uint8_t)(s[2] * per);
                    n->ease[k] = s[3];
                    n->offset[k] = (uint8_t)(s[4] * per);
                    s += 5;
                    for (j = 0; j < n->len[k]; j++) {
                        uint32_t z;
                        if (e - s < 1)
                            return 0;
                        z = *s++;
                        if (ver == 1u) {
                            n->step[k][j] = (int16_t)(v1_place(q, (float)(old[k] + (int8_t)(uint8_t)z)) - n->p[k]);
                            continue;
                        }
                        if (z >= 128u) {
                            if (e - s < 1)
                                return 0;
                            z = (z & 127u) << 8 | *s++;
                        }
                        n->step[k][j] = (int16_t)(z & 1u ? -(int32_t)(z >> 1) - 1 : (int32_t)(z >> 1));
                        if (ver == 2u)
                            n->step[k][j] = (int16_t)(v2_units(q, old[k] + n->step[k][j]) - n->p[k]);
                    }
                }
            }
            n->ky = 0;
            if (how >> 3 & 1u) {
                if (e - s < 1)
                    return 0;
                n->ky = *s++;
            }
            for (k = 0; k < LG_NP; k++) {
                const lg_param_t *q = &d->p[k];
                int32_t far, w = q->hi - q->lo, t;
                n->to[k] = 0;
                decay_set(n, k, DECAY_FIRST);
                if (!knob_key(n, k))
                    continue;
                if (q->kind == PK_NONE || e - s < (ver == 6u ? 2 : ver == 7u ? 3 : 4))
                    return 0;
                far = get16(s);
                s += 2;
                if (ver == 6u) {
                    if (far < q->lo || far > q->hi)
                        return 0;
                    far -= n->p[k];
                    t = v6[knob_key(n, k) - 1u];
                } else if (ver == 7u) {
                    t = 2 * *s++;            /* (it was fiftieths) */
                } else {
                    t = get16(s);
                    s += 2;
                }
                if (far < -w || far > w || t < 0 || t > (int32_t)DECAY_MAX)
                    return 0;
                decay_set(n, k, (uint32_t)t);
                n->to[k] = (int16_t)far;
            }
            n->glen = n->goff = 0;
            n->gfast = FAST_1;
            n->gate = 0;
            if (how >> 4) {
                if (e - s < 5 || s[0] > NSTEP || s[1] >= NFAST || s[2] >= HUNDREDTH)
                    return 0;
                n->glen = s[0];
                n->gfast = s[1];
                n->goff = s[2];
                n->gate = (uint16_t)get16(s + 3);
                s += 5;
            }
            if (aspect)
                aspect_now(n);
            n->ph[0] = n->ph[1] = 0.0f;
            ch[b].ix[i] = (uint8_t)at++;
        }
        if (!chain_ok(&ch[b]))
            return 0;
    }
    return s == e;
}

/* The slots in the flash (plat_data), 0xB7000..0xCFFFF: clear of where the author's other firmwares for the FM-1 keep
 * theirs (up to 0xB6FFF and from 0xDA000). Each slot two copies, a save writes the older one: the sectors it needs
 * erased, the patch, read back, its header last. So a save that breaks off leaves the one before it.
 * The journal: a byte for each slot loaded or saved, the last one what the next start begins with; and one for each
 * change on GLO's second page (SHOW_MARK: not in a patch). Bytes go in with no
 * erase (an erase stops everything for tens of ms: the pictures would halt at a load); a save erases it when it is full */
#define NSLOT 4u
#define SEL_NEW NSLOT
#define SLOT_LO 0xB7000u
#define SLOT_SPAN 0x3000u                    /* a copy: three sectors */
#define SLOT_BODY 256u                       /* the patch's place in it */
#define SLOT_JOURNAL 0xCF000u
#define SHOW_MARK 0xC0u                      /* the journal's other bytes: GLO's second page (show.on, 5 bits) */
#define SHOW_WAS 0x20u                       /* in one of those: an earlier build's, some of its bits meant other things */
#define SLOT_MAGIC 0x3150474Cu               /* "LGP1" */
#define JOURNAL_MAGIC 0x314A474Cu            /* "LGJ1" */
#define SLOT_VER 8u                          /* (1 to 7 are read too) */
#define SLOT_TAGS 12u
#define SECTOR 4096u
_Static_assert(SLOT_BODY + PATCH_MAX == SLOT_SPAN, "a slot's copy holds any patch");
_Static_assert(SLOT_LO + 2u * NSLOT * SLOT_SPAN <= SLOT_JOURNAL, "the journal is after the slots");
typedef struct {
    uint32_t magic, ver, seq, len, crc;      /* seq: the save's number, over all slots */
    uint8_t tags[SLOT_TAGS];                 /* the kinds its output chain begins with (0xFF: no more) */
    uint32_t hcrc;                           /* of what is above */
} slot_hdr_t;
static struct {
    struct {
        uint8_t copy;                        /* the newer one; 2: none */
        uint32_t seq;
        uint8_t tags[SLOT_TAGS];
    } s[NSLOT];
    int32_t slot;                            /* loaded or saved last: the one in use; -1 none */
    uint32_t sel;                            /* chosen on the page; SEL_NEW: the row under the slots */
    uint8_t job;                             /* flash work asked for: run between two pictures */
    uint8_t at;                              /* the slot it is about: the one chosen when it was asked for */
    uint8_t ask;                             /* OCT- pressed once: again, and the chosen slot is deleted */
    uint32_t bpm10;                          /* the tempo in the patch loaded last */
    char word[40];
} sl;

enum { JOB_NONE, JOB_SAVE, JOB_DELETE, JOB_NOTE };   /* NOTE: the slot in use, into a journal that is full */

static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

static uint32_t slot_at(uint32_t s, uint32_t copy) { return SLOT_LO + (s * 2u + copy) * SLOT_SPAN; }

static int slot_head(uint32_t s, uint32_t copy, slot_hdr_t *h)   /* 1: a save is there (its header is whole) */
{
    const uint8_t *f = plat_data(slot_at(s, copy));
    uint8_t *o = (uint8_t *)h;
    uint32_t i;
    if (!f)
        return 0;
    for (i = 0; i < sizeof *h; i++)
        o[i] = f[i];
    return h->magic == SLOT_MAGIC && h->ver && h->ver <= SLOT_VER && h->len <= PATCH_MAX && h->hcrc == crc32(o, sizeof *h - 4u);
}

static int slot_whole(uint32_t s, uint32_t copy, slot_hdr_t *h)   /* 1: and the patch after it */
{
    const uint8_t *f = plat_data(slot_at(s, copy) + SLOT_BODY);
    return f && slot_head(s, copy, h) && crc32(f, h->len) == h->crc;
}

static void slot_look(uint32_t s)            /* what is in slot s */
{
    slot_hdr_t h;
    uint32_t c, i;
    sl.s[s].copy = 2;
    for (c = 0; c < 2u; c++)
        if (slot_head(s, c, &h) && (sl.s[s].copy > 1u || h.seq > sl.s[s].seq)) {
            sl.s[s].copy = (uint8_t)c;
            sl.s[s].seq = h.seq;
            for (i = 0; i < SLOT_TAGS; i++) {
                uint32_t t = kind_now(h.tags[i], h.ver);
                sl.s[s].tags[i] = LG_GROUP(t) < GR_N && (t & 15u) < lg_group_n(LG_GROUP(t)) ? (uint8_t)t : 0xFFu;
            }
        }
}

static int slot_empty(uint32_t s) { return s < NSLOT && sl.s[s].copy > 1u; }
static uint32_t slot_free(void)              /* an empty one: the one chosen last, or the first; none: the first of all */
{
    uint32_t s;
    if (slot_empty(sl.sel))
        return sl.sel;
    for (s = 0; s < NSLOT; s++)
        if (sl.s[s].copy > 1u)
            return s;
    return 0;
}

static uint32_t journal_end(void)            /* where its next byte goes; 0: it is not one yet */
{
    const uint8_t *j = plat_data(SLOT_JOURNAL);
    uint32_t i = 4u;
    if (!j || (j[0] | (uint32_t)j[1] << 8 | (uint32_t)j[2] << 16 | (uint32_t)j[3] << 24) != JOURNAL_MAGIC)
        return 0;
    while (i < SECTOR && j[i] != 0xFFu)
        i++;
    return i;
}

static uint32_t journal_last(uint32_t mark)   /* the last byte of a kind in it: SHOW_MARK, or 0 a slot's. 0xFF: none */
{
    const uint8_t *j = plat_data(SLOT_JOURNAL);
    uint32_t i = journal_end();
    for (; i > 4u; i--)
        if (mark ? (j[i - 1u] & mark) == mark : j[i - 1u] < NSLOT)
            return j[i - 1u];
    return 0xFFu;
}

static int journal_put(uint32_t i, uint32_t v)
{
    static uint8_t io[1];
    io[0] = (uint8_t)v;
    return plat_data_write(SLOT_JOURNAL + i, io, 1u);
}

static void journal_add(uint32_t v, int saving)   /* saving: it may be begun again (an erase: everything stops a moment).
                                              * Else a slot that finds it full waits for that moment (run) */
{
    static uint8_t io[4];
    uint32_t i = journal_end(), k;
    if (journal_last(v < NSLOT ? 0u : SHOW_MARK) == v)
        return;
    if (!i || i >= SECTOR) {
        uint32_t keep[2] = {journal_last(SHOW_MARK), journal_last(0)};
        if (!saving && !sl.job)
            sl.job = JOB_NOTE;
        if (!saving || plat_data_erase(SLOT_JOURNAL))
            return;
        io[0] = (uint8_t)JOURNAL_MAGIC;
        io[1] = (uint8_t)(JOURNAL_MAGIC >> 8);
        io[2] = (uint8_t)(JOURNAL_MAGIC >> 16);
        io[3] = (uint8_t)(JOURNAL_MAGIC >> 24);
        if (plat_data_write(SLOT_JOURNAL, io, 4u))
            return;
        i = 4u;
        for (k = 0; k < 2u; k++)             /* (what it said, but for what comes now) */
            if (keep[k] != 0xFFu && (keep[k] < NSLOT) != (v < NSLOT))
                journal_put(i++, keep[k]);
    }
    journal_put(i, v);
}

enum { SAVE_BAD, SAVE_BIG, SAVE_OK };
static struct {                              /* GLO's second page: what the screen shows besides, MASTER */
    uint8_t on;                              /* SHOW_.. */
    uint8_t keep;                            /* changed: to be written, when the screen has taken its last part (run) */
} show;
enum { SHOW_FPS_S = 1u, SHOW_FPS = 2u, SHOW_LOAD = 4u, SHOW_LOAD_S = 8u, SHOW_MASTER = 16u };   /* _S: small. (1 and 8
                                              * were others' in earlier builds, SHOW_WAS: the tempo's, always there now;
                                              * MASTER off, while it was on at first) */
static const uint8_t SHOW_KNOB[LG_NP][2] = {{SHOW_FPS_S, SHOW_FPS}, {SHOW_LOAD_S, SHOW_LOAD}, {0, 0}, {SHOW_MASTER, 0}};
                                             /* each knob's, a step to the right of off, two */
static uint32_t show_level(uint32_t k) { return show.on & SHOW_KNOB[k][1] ? 2u : show.on & SHOW_KNOB[k][0] ? 1u : 0u; }

static int slot_save(uint32_t s, uint8_t *im)   /* im: PATCH_MAX bytes of RAM to work in. Not OK: what was in the slot is
                                              * still there */
{
    static slot_hdr_t h;
    uint32_t len = patch_pack(im), keep = sl.s[s].copy, at, i;
    const uint8_t *f;
    int ok;
    if (!len)
        return SAVE_BIG;
    if (keep < 2u && !slot_whole(s, keep, &h) && slot_whole(s, keep ^ 1u, &h))
        keep ^= 1u;                          /* (the newer one is damaged: over that, not over the one that can be read) */
    at = slot_at(s, keep == 0u);
    f = plat_data(at);
    ok = f != 0;
    h.magic = SLOT_MAGIC;
    h.ver = SLOT_VER;
    h.seq = 0;
    for (i = 0; i < NSLOT; i++)
        if (sl.s[i].copy < 2u && sl.s[i].seq > h.seq)
            h.seq = sl.s[i].seq;
    h.seq++;
    h.len = len;
    h.crc = crc32(im, len);
    for (i = 0; i < SLOT_TAGS; i++)
        h.tags[i] = i < ch[sent].n ? nodes[ch[sent].ix[i]].type : 0xFFu;
    h.hcrc = crc32((const uint8_t *)&h, sizeof h - 4u);
    for (i = 0; ok && i < SLOT_BODY + len; i += SECTOR)
        ok = plat_data_erase(at + i) == 0;
    ok = ok && plat_data_write(at + SLOT_BODY, im, len) == 0 && crc32(f + SLOT_BODY, len) == h.crc
         && plat_data_write(at, &h, sizeof h) == 0;
    slot_look(s);
    ok = ok && sl.s[s].seq == h.seq && sl.s[s].copy < 2u;
    if (ok)
        journal_add(s, 1);
    return ok ? SAVE_OK : SAVE_BAD;
}

static int slot_delete(uint32_t s)           /* the older copy first: cut short, the slot is still what it was. Only what
                                              * is a save of ours is erased (its header's sector) */
{
    slot_hdr_t h;
    uint32_t t, newest = sl.s[s].copy;
    for (t = 0; newest < 2u && t < 2u; t++) {
        uint32_t c = newest ^ (t ^ 1u);
        if (slot_head(s, c, &h) && plat_data_erase(slot_at(s, c)))
            break;
    }
    slot_look(s);
    if (sl.s[s].copy < 2u)
        return 0;
    if (sl.slot == (int32_t)s)               /* (the patch plays on, in no slot) */
        sl.slot = -1;
    if (back.slot == (int32_t)s)
        back.slot = -1;
    return 1;
}

enum { LOAD_NONE, LOAD_BAD, LOAD_BIG, LOAD_OLD, LOAD_OK };
static int slot_load(uint32_t s)             /* the patch before it stays in back, for undo */
{
    slot_hdr_t h;
    const uint8_t *f = 0;
    uint32_t c = 0, t;
    if (sl.s[s].copy > 1u)
        return LOAD_NONE;
    for (t = 0; t < 2u; t++) {               /* the newer copy; should it be damaged, the one before */
        c = sl.s[s].copy ^ t;
        f = plat_data(slot_at(s, c) + SLOT_BODY);
        if (slot_whole(s, c, &h))
            break;
    }
    if (t > 1u)
        return LOAD_BAD;                     /* (nothing touched: not back either) */
    back.len = patch_pack(back.im);
    if (!back.len)                           /* (what is there could not be come back to) */
        return LOAD_BIG;
    back.slot = (int8_t)sl.slot;
    back.ok = 1;
    if (!patch_unpack(f, h.len, h.ver)) {    /* (whole, and yet no patch of this version's) */
        patch_unpack(back.im, back.len, SLOT_VER);
        back.ok = 0;
        return LOAD_BAD;
    }
    sl.bpm10 = f[2] | (uint32_t)f[3] << 8;
    sl.s[s].copy = (uint8_t)c;               /* (the next save goes over the other: the older, or the damaged one) */
    sl.s[s].seq = h.seq;
    return t ? LOAD_OLD : LOAD_OK;
}

static void slots_boot(void)                 /* a start: the slot used last of those there, with its tempo */
{
    const uint8_t *j = plat_data(SLOT_JOURNAL);
    uint32_t s, i = journal_end(), seq = 0;
    int32_t last = -1;
    for (s = 0; s < NSLOT; s++) {
        slot_look(s);
        if (sl.s[s].copy < 2u && sl.s[s].seq > seq) {
            seq = sl.s[s].seq;
            last = (int32_t)s;               /* (no journal: the newest save) */
        }
    }
    s = journal_last(SHOW_MARK);
    show.on = (uint8_t)(s == 0xFFu ? 0u : s & (s & SHOW_WAS ? SHOW_FPS | SHOW_LOAD | SHOW_MASTER : 31u));
    show.keep = 0;
    while (i > 4u && (j[i - 1u] >= NSLOT || sl.s[j[i - 1u]].copy > 1u))
        i--;                                 /* (deleted since) */
    if (i > 4u)
        last = j[i - 1u];
    sl.slot = -1;
    if (last >= 0 && slot_load((uint32_t)last) >= LOAD_OLD) {
        bpm10 = (uint32_t)clamp((int32_t)sl.bpm10, 400, 2400);
        sl.slot = last;
        ed = sent;
    }
    back.ok = 0;
}

/* ----------------------------------------------------------------- picking --- */
enum { PICK_NONE, PICK_ADD, PICK_CHANGE };
static struct {
    uint8_t mode;
    uint32_t group, k;                       /* the kind picked now: k in its group */
} pick;
enum { FACE_KNOBS, FACE_LFO, FACE_SEQ, FACE_KINDS, FACE_SLOTS, FACE_SHOW, FACE_FX, FACE_ENV };
#define AWAY(f) ((f) >= FACE_SLOTS && (f) <= FACE_FX)   /* a page that is not about the chain: it is out of reach */
enum { GAP_NONE, GAP_END, GAP_OPEN };
static struct {
    uint8_t gap;                             /* the focus is on an empty place, after the focused node: GAP_END by
                                              * SELECT, past the last one; GAP_OPEN by OCT+, anywhere */
    uint8_t face, target;                    /* target: the knob the LFO, SEQ and ENV pages are about (the last one
                                              * touched) */
    uint8_t whole;                           /* the ENV and SEQ pages: about the node's off and on, not a knob */
    uint8_t tempo;                           /* PLAY held and a knob turned: the tempo in the knobs' place */
    const char *msg;
    uint32_t msg_until;
    uint32_t group;                          /* the white keys' */
    uint8_t last[GR_N];                      /* each group's kind added last: where OCT+ starts */
} ui;
static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;

/* What the cores' time goes into. The first core: always in one of these, changed where another begins and put back where
 * it ends (ld_to), so what is fed to the screen in the middle of the drawing counts as the screen's. Nothing to do:
 * LD_FREE, with the passes of the main loop that only look at the panel and the USB. The second: its jobs' own time */
enum { LD_FREE, LD_DRAW, LD_JPEG, LD_SCREEN, LD_WAIT, LD_N };   /* LD_WAIT: for the second core, or the screen */
static struct {
    uint32_t at, in, sum[LD_N];              /* in it since; which; ticks this second */
} ld;
static uint32_t ld_to(uint32_t in)           /* -> the one before */
{
    uint32_t now = plat_ticks24(), was = ld.in;
    ld.sum[was] += now - ld.at;
    ld.at = now;
    ld.in = in;
    return was;
}

enum { UI_HEAD = 1u, UI_CHAIN = 2u, UI_KNOBS = 4u, UI_ALL = 7u, UI_BARS = 8u, UI_OVER = 16u };   /* UI_BARS: a
                                              * strip of UI_KNOBS's, when nothing else waits; UI_OVER: the
                                              * figures over the picture */
static struct {
    uint8_t fresh;                           /* a picture made since the screen's last started */
    uint32_t band, left;                     /* the next band; bands of the picture still to send */
    uint32_t shot;                           /* that picture (of pict): the same for its three bands */
    uint32_t ui_run;                         /* panel rows sent in a row */
    uint32_t ui_dirty;
    uint32_t bands;
    uint32_t t_sec, b_sec, f_sec, p_sec, c1_sec[2], c0_acc;
    uint32_t usb10, pic10;                   /* the last second: frame rates (tenths) */
    uint32_t c0;                             /* % of it from the drawing's and the JPEG's beginning to their end: near 100,
                                              * pictures are lost (on the console only) */
    uint32_t pc[LD_N], pc1[2], two;          /* % the first core drew, .. (ld), the second drew, encoded; it is on */
    int32_t rnd, enc, bytes;                 /* smoothed: draw and encode (us), the JPEG's size */
} scr;

static void say(const char *m)               /* a word in the header, a moment */
{
    ui.msg = m;
    ui.msg_until = plat_ms() + 1200u;
    scr.ui_dirty |= UI_HEAD;
}

static uint32_t nknobs(uint32_t type)
{
    uint32_t k = 0;
    while (k < LG_NP && lg_def(type)->p[k].kind != PK_NONE)
        k++;
    return k;
}

static uint32_t seq_len(const node_t *n) { return ui.whole ? n->glen : n->len[ui.target]; }   /* the SEQ page's list */

static uint32_t step_tap;                    /* SEQ: steps pressed, no knob turned yet (let go so: the list goes to there) */

static void focus_new(void)                  /* the focus on another node, or another kind there */
{
    uint32_t n = nknobs(node_at(ch[ed].focus)->type);
    step_tap = 0;
    if (ui.target >= n)
        ui.target = 0;
    if (LG_GROUP(node_at(ch[ed].focus)->type) == GR_SOURCE)
        ui.whole = 0;
    if (!n && (ui.face == FACE_LFO || ui.face == FACE_SEQ || ui.face == FACE_ENV))
        ui.face = FACE_KNOBS;
    scr.ui_dirty |= UI_ALL;
}

static uint32_t fits(uint32_t group)         /* groups whose kinds can take each other's place */
{
    return group == GR_SOURCE ? 0u : group <= GR_COLOR ? 1u : 2u;
}

static void pick_start(uint32_t mode)
{
    uint32_t t = node_at(ch[ed].focus)->type;
    pick.mode = (uint8_t)mode;
    pick.group = mode == PICK_ADD ? ui.group : LG_GROUP(t);
    pick.k = mode == PICK_ADD ? ui.last[pick.group] : t & 15u;
    ui.face = FACE_KNOBS;
    scr.ui_dirty |= UI_ALL;
}

static struct { uint8_t on, tap, turned; } oct;   /* OCT+ held since it opened a place, or pressed on one (tap);
                                              * ALGORITHM turned meanwhile */

static void pick_end(void)                   /* never mind */
{
    oct.on = 0;
    if (pick.mode)
        scr.ui_dirty |= UI_ALL;
    pick.mode = PICK_NONE;
}

static void add(uint32_t type)
{
    int r = chain_add(type);
    ui.last[LG_GROUP(type)] = (uint8_t)(type & 15u);
    if (r == ADD_FULL) {
        say("FULL: 24 NODES");
        return;
    }
    if (r == ADD_DEEP) {
        say("BRANCHES: 3 DEEP AT MOST");
        return;
    }
    ui.gap = GAP_NONE;
    ui.target = ui.whole = 0;
}

static void gap_close(void)                  /* the place OCT+ opened (the end's is SELECT's: it stays) */
{
    if (ui.gap == GAP_OPEN) {
        ui.gap = GAP_NONE;
        scr.ui_dirty |= UI_ALL;
    }
}

static void pick_take(void)                  /* the kind picked goes into the chain */
{
    uint32_t mode = pick.mode, type = pick.group << 4 | pick.k;
    pick_end();
    if (mode == PICK_ADD)
        add(type);
    else if (mode == PICK_CHANGE)
        chain_retype(type);
    focus_new();
}

static void pick_turn(int32_t d)             /* round its group */
{
    int32_t n = (int32_t)lg_group_n(pick.group), k = ((int32_t)pick.k + d) % n;
    pick.k = (uint32_t)(k < 0 ? k + n : k);
    scr.ui_dirty |= UI_ALL;
}

static void slot_word(const char *a, uint32_t s, const char *b)   /* "SAVED 2" */
{
    uint32_t i = 0;
    while (*a && i < sizeof sl.word - 2u)
        sl.word[i++] = *a++;
    sl.word[i++] = (char)('1' + s);
    while (*b && i < sizeof sl.word - 1u)
        sl.word[i++] = *b++;
    sl.word[i] = 0;
    say(sl.word);
}

static uint32_t bufs_drawn;                  /* those whose picture is their chain's, from the last frame */
static void patch_new(void)                  /* another patch in the chains: the panel at its focus */
{
    bufs_drawn = 0;
    pick.mode = PICK_NONE;
    oct.on = 0;
    flip.on = 0;                             /* (other nodes, their numbers perhaps the same) */
    ui.gap = GAP_NONE;
    ui.face = FACE_KNOBS;
    ui.target = ui.whole = 0;
    focus_new();
}

static void slots_load(void)                 /* the page's OCT+ */
{
    int r = slot_load(sl.sel);
    if (r == LOAD_BAD || r == LOAD_NONE) {   /* (an empty one does not come here: slots_new) */
        slot_word("SLOT ", sl.sel, " IS DAMAGED");
        return;
    }
    if (r == LOAD_BIG) {                     /* (nor could it be saved: it would be lost) */
        say("TOO MANY LISTS TO LEAVE");
        return;
    }
    sl.slot = (int32_t)sl.sel;
    ed = sent;                               /* (the screen: what goes out) */
    journal_add(sl.sel, 0);
    patch_new();
    if (r == LOAD_OLD)
        slot_word("DAMAGED: ", sl.sel, "'S SAVE BEFORE");
    else
        slot_word("LOADED ", sl.sel, "  [EDIT]+[OCT-] GOES BACK");
}

static void slots_new(void)                  /* OCT+ on NEW, or on an empty slot: the first chains, o0 sent out, no slot
                                              * (so that a save does not go over the last one) */
{
    uint32_t b;
    back.len = patch_pack(back.im);
    if (!back.len) {
        say("TOO MANY LISTS TO LEAVE");
        return;
    }
    back.slot = (int8_t)sl.slot;
    for (b = 0; b < LG_BUFS; b++)            /* (every node free) */
        ch[b].n = 0, undo_none(b);
    grab.moved = 0;
    next_id = 0;                             /* (so RANDOM and DRIFT go as after a start, too) */
    chains_first();
    sent = 0;
    sl.slot = -1;
    back.ok = 1;                             /* (after the chains' changes: touched) */
    patch_new();
    say("NEW  [EDIT]+[OCT-] GOES BACK");
}

static void slots_back(void)                 /* undo right after a load, or NEW */
{
    patch_unpack(back.im, back.len, SLOT_VER);
    sl.slot = back.slot;
    back.ok = 0;
    if (sl.slot >= 0)
        journal_add((uint32_t)sl.slot, 0);
    patch_new();
    say("BACK TO THE PATCH BEFORE");
}

static void slots_save(uint8_t *im)          /* the page's SAVE */
{
    int r = slot_save(sl.at, im);
    if (r != SAVE_OK) {
        if (r == SAVE_BIG)
            say("TOO MANY LISTS TO SAVE");
        else
            slot_word("COULD NOT SAVE ", sl.at, "");
        return;
    }
    sl.slot = (int32_t)sl.at;
    slot_word("SAVED ", sl.at, "");
    ui.face = FACE_KNOBS;
    scr.ui_dirty |= UI_ALL;
}

static void slots_delete(void)               /* the page's second OCT-: the page stays */
{
    slot_word(slot_delete(sl.at) ? "DELETED " : "COULD NOT DELETE ", sl.at, "");
    scr.ui_dirty |= UI_KNOBS;
}

/* ----------------------------------------------------------------- effects --- */
/* The FX page: the black keys, in their groups on the keyboard (3 2 3 2 1): three free ones; light; time; time in pieces;
 * GLITCH. The free ones, OP1, OP2, OP3, move knobs of the chains, and have nodes on, as the ENV page gave them to them. The others
 * are what a chain cannot do itself, on what goes out, whatever chain that is, while the key is held.
 *
 * BLACK, STROBE, GLITCH: as the picture is read, for the screen and for the camera (engine/out.c), so that a chain that
 * reads its own last frame has nothing of them in it. The others are the time of the buffer sent out, and of those it
 * reads, their LFOs and lists too:
 *   FREEZE    it slows down, in as long as STOP IN says, and then is not drawn, and stands still until the key is let go
 *             (another one sent out meanwhile: they change pictures, and a chain that reads its own goes on from the
 *             other's)
 *   REVERSE, RUSH   its time backwards, faster
 *   ROLL      from where it was at the press, again on each line of the beat's grid
 *   STUTTER   drawn on those lines only; its time goes on
 * Let go, the LFOs and lists are back on the beat; the movement goes on from where it is */
enum { FX_BLACK = 3, FX_STROBE, FX_FREEZE, FX_REVERSE, FX_RUSH, FX_ROLL, FX_STUTTER, FX_GLITCH, FX_N };   /* (their black
                                              * keys' places) */
#define FX_NK 2u                             /* their knobs, K1 and K2 */
static const char *const GRID_NAME[] = {"1/2", "1/4", "1/8", "1/16", "1/32"};
#define GRID(v) (0.5f * (float)(1u << (v)))  /* that many a beat */
static const char *const BACK_NAME[] = {"1/2", "1", "2", "4"};
static const char *const STROBE_NAME[] = {"WHITE", "BLACK"};
static const struct {
    const char *name;
    struct {
        const char *name;                    /* 0: no such knob */
        uint16_t lo, hi, def;
        const char *const *names;
        const char *before, *after;          /* round the number */
        uint8_t cents;                       /* 1: in hundredths */
    } k[FX_NK];
} FX[FX_N] = {
    {"OP1", {{0}}}, {"OP2", {{0}}}, {"OP3", {{0}}},   /* (theirs are on the ENV page) */
    {"BLACK", {{"AMOUNT", 10, 100, 100, 0, "", "%", 0}, {0}}},
    {"STROBE", {{"RATE", 1, 4, 3, GRID_NAME, "", "", 0}, {"COLOR", 0, 1, 0, STROBE_NAME, "", "", 0}}},
    {"FREEZE", {{"STOP IN", 0, 400, 0, 0, "", " S", 1}, {0}}},
    {"REVERSE", {{"SPEED", 0, 3, 1, BACK_NAME, "x", "", 0}, {0}}},
    {"RUSH", {{"SPEED", 2, 8, 4, 0, "x", "", 0}, {0}}},
    {"ROLL", {{"LENGTH", 0, 3, 2, GRID_NAME, "", "", 0}, {0}}},
    {"STUTTER", {{"RATE", 1, 4, 2, GRID_NAME, "", "", 0}, {0}}},
    {"GLITCH", {{"AMOUNT", 1, 100, 60, 0, "", "%", 0}, {0}}},
};
#define PICT_NONE 0xFFu
static struct {
    uint32_t on;                             /* bit FX_*: on now */
    uint32_t down;                           /* keys down since a page that has them */
    uint32_t due;                            /* pressed since the last picture: in the next one, let go or not */
    uint32_t sel;                            /* the knobs': the one pressed last */
    uint16_t v[FX_N][FX_NK];                 /* their knobs */
    float since[NKEY];                       /* the free keys: seconds since they were let go */
    uint8_t still;                           /* FREEZE, STUTTER: that picture (of pict), or PICT_NONE */
    uint8_t roll, stutter;                   /* they go on */
    uint8_t stopped;                         /* FREEZE: it stands still */
    float slow;                              /* its seconds so far */
    uint32_t roll_line, stutter_line;        /* the last line of their grids */
    float from;                              /* ROLL: the beat it goes back to, as the lists have it, */
    int32_t from_lap;                        /* and its lap */
    float off;                               /* beats the lists and LFOs of what goes out are from the true one, now; */
    int32_t lap;                             /* laps, too */
} fx;
static struct {                              /* ROLL: every node's movement at the press */
    uint32_t who;                            /* (its number and kind: another one there since keeps its own) */
    float ph[2];
} fx_from[NNODES] PLAT_POOL;
static lg_fx_t fx_now;                       /* the ones of the picture's way out, for the last picture made */
static lg_out_t fx_cam PLAT_POOL, fx_lcd PLAT_POOL;   /* the same, by rows: the camera's; the screen's, whose picture may be
                                              * an older one */

#ifdef PLAT_HOST
static uint8_t fx_through;                   /* `through 1`: a picture goes the effects' way without any too */
static uint32_t key_hits;                    /* pictures that were the first with a free key's press */
#endif

static uint32_t shown(void) { return ui.face == FACE_FX ? sent : ed; }   /* the buffer on the screen */

#define LONG_AGO 60.0f
static void fx_reset(void)
{
    uint32_t i, k;
    fx.on = fx.down = fx.due = 0;
    fx.sel = FX_BLACK;
    fx.still = PICT_NONE;
    fx.roll = fx.stutter = fx.stopped = 0;
    fx.off = fx.slow = 0.0f;
    fx.lap = 0;
    for (i = 0; i < NKEY; i++)
        fx.since[i] = LONG_AGO;
    for (i = 0; i < FX_N; i++)
        for (k = 0; k < FX_NK; k++)
            fx.v[i][k] = FX[i].k[k].def;
    fx_now.on = 0;
    fx_cam.on = fx_lcd.on = 0;
}

static int node_off(const node_t *n)         /* now: its key held, and ARP, each have it the other way */
{
    return (n->off ^ (n->oky && fx.on >> (n->oky - 1u) & 1u)) != flipped(n);
}

static int gate_off(const node_t *n)         /* its own list has it off now (node_off: not at all, whatever the list) */
{
    return n->glen && !(n->gate >> gate_at(n) & 1u);
}

static void keys_step(float dt)              /* a picture's time */
{
    uint32_t i;
#ifdef PLAT_HOST
    static uint32_t was;
    for (i = 0; i < NKEY; i++)
        key_hits += (fx.on & ~was) >> i & 1u;
    was = fx.on;
#endif
    for (i = 0; i < NKEY; i++)
        fx.since[i] = fx.on >> i & 1u ? 0.0f : fm_minf(fx.since[i] + dt, LONG_AGO);
}

static float key_level(const node_t *n, uint32_t k)   /* how much of knob k's way to TO it has now, 0..1: all of it at once
                                              * and while the key is held, then less until its DECAY is over */
{
    uint32_t key = knob_key(n, k);
    float t = 0.01f * (float)decay_of(n, k);
    if (!key)
        return 0.0f;
    if (fx.on >> (key - 1u) & 1u)
        return 1.0f;
    return fx.since[key - 1u] < t ? 1.0f - fx.since[key - 1u] / t : 0.0f;
}

static void fx_press(uint32_t i)
{
    fx.down |= 1u << i;
    fx.due |= 1u << i;
    fx.sel = i;
    scr.ui_dirty |= UI_KNOBS;
}

static void fx_keys(uint32_t keys)           /* the keys down now, on whatever page */
{
    uint32_t i, on;
    for (i = 0; i < FX_N; i++)
        if (!(keys >> BK[i] & 1u))
            fx.down &= ~(1u << i);
    on = fx.down | fx.due;
    if (on != fx.on && (ui.face == FACE_FX || ui.face == FACE_ENV))
        scr.ui_dirty |= UI_KNOBS;
    if ((on ^ fx.on) & ((1u << NKEY) - 1u))
        for (i = 0; i < ch[shown()].n; i++)
            if (nodes[ch[shown()].ix[i]].oky)   /* (off, or on) */
                scr.ui_dirty |= UI_HEAD | UI_CHAIN;
    fx.on = on;
}

static float fx_rate(void)                   /* the time of what goes out: so many times as fast, below 0 backwards */
{
    float r = fx.on >> FX_RUSH & 1u ? (float)fx.v[FX_RUSH][0] : 1.0f;
    return fx.on >> FX_REVERSE & 1u ? -0.5f * (float)(1u << fx.v[FX_REVERSE][0]) * r : r;
}

static float fx_freeze(float dt)             /* FREEZE: how much of its speed what goes out has left, 0 = it stands still */
{
    float t = 0.01f * (float)fx.v[FX_FREEZE][0];
    if (!(fx.on >> FX_FREEZE & 1u)) {
        fx.slow = 0.0f;
        fx.stopped = 0;
        return 1.0f;
    }
    fx.slow += dt;
    if (fx.slow >= t)
        fx.stopped = 1;                      /* (until it is let go, also when K1 is turned up) */
    return fx.stopped ? 0.0f : 1.0f - fx.slow / t;
}

#define MASTER_LO 64u                        /* (the pot's ends: 0..4092 on the device, and no two are alike) */
#define MASTER_HI 4000u
static uint32_t master_dim(void)             /* the light MASTER gives what goes out: 256 as it is, 0 black */
{
    static uint32_t at = 4096u;              /* where it is, but for the pot's noise */
    uint32_t v = plat_master();
    if (v + 12u < at || v > at + 12u || v <= MASTER_LO || v >= MASTER_HI)
        at = v;
    if (!(show.on & SHOW_MASTER) || at >= MASTER_HI)
        return 256u;
    return at <= MASTER_LO ? 0u : (at - MASTER_LO) * 256u / (MASTER_HI - MASTER_LO);
}

static uint32_t out_dim(void) { return fx_now.on ? fx_now.dim : 256u; }   /* the light of what goes out, 256: as it is */

static void fx_picture(void)                 /* a picture was made: the effects on its way out, in time with the beat, and
                                              * MASTER over all of them */
{
    lg_fx_t *f = &fx_now;
    uint32_t on = fx.on, m = master_dim();
    f->dim = 256u;
    f->white = f->tear = 0;
    f->seed = (uint32_t)(beat * 8.0f);
    if (on >> FX_BLACK & 1u) {
        f->dim = (uint16_t)(256u - fx.v[FX_BLACK][0] * 256u / 100u);
    } else if (on >> FX_STROBE & 1u) {       /* the first half of each */
        float b = beat * GRID(fx.v[FX_STROBE][0]);
        if (b - (float)(int32_t)b < 0.5f) {
            if (fx.v[FX_STROBE][1])
                f->dim = 0;
            else
                f->white = 1;
        }
    }
    if (on >> FX_GLITCH & 1u)                /* other strips each 1/32 */
        f->tear = (uint8_t)fx.v[FX_GLITCH][0];
    f->dim = (uint16_t)(f->dim * m >> 8);
    f->on = m < 256u || (on & (1u << FX_BLACK | 1u << FX_STROBE | 1u << FX_GLITCH)) != 0;
#ifdef PLAT_HOST
    f->on |= fx_through;
#endif
    lg_out_set(&fx_cam, f);
    fx.due = 0;
}

/* ------------------------------------------------------------------ frames --- */
#define PIC_H 135u                           /* the screen: the picture, in bands; the panel's parts under it */
#define BAND 45u
#define HEAD_H 18u
#define CHAIN_H 24u
#define KNOB_H 63u
#define OUT_TMP ((uint8_t *)(cv_px + 240u * KNOB_H))   /* the first core's room for the effects: the canvas's end, under its
                                              * highest part (only the start's wordmark is there too) */
_Static_assert((APP_CANVAS_PX - 240u * KNOB_H) * 2u >= LG_OUT_ROOM, "it is there");
static uint8_t pict[LG_BUFS + 1u][FB_BYTES] PLAT_POOL;   /* the buffers' pictures and one being drawn: done, it takes its
                                              * buffer's place, and the old picture is the next one to draw into */
static uint32_t cur[LG_BUFS], spare, gray;   /* each buffer's picture; bit b of gray: it has no colour */
#ifdef PLAT_HOST
static uint32_t drawn[LG_BUFS + 1u], drawn_n;   /* the simulator: which picture each of pict holds, counted */
#endif
static uint32_t last_ticks, pic_t3, pics;    /* the last picture's time (thirds of a ms); pictures made */

static int c1_wait(void)                     /* plat_cpu2_wait, counted */
{
    uint32_t was = ld_to(LD_WAIT);
    int r = plat_cpu2_wait();
    ld_to(was);
    return r;
}
static volatile uint32_t c1_ticks[2];        /* the second core's time in jobs: drawing, the JPEG */
static uint32_t cpu2_dropped;

/* A picture's rows, from both ends: the first core from the top, the second from the bottom, a row at a time until they
 * meet, so neither waits for the other but at the end, and the second goes on while the first feeds the screen. Each
 * says which row it is at before it draws it, and only it writes that word. Where they meet both may draw the same row:
 * the same bytes. The first goes on until it is at the second's row, so a second core that stops early leaves no gap */
static volatile uint32_t row_top, row_low;   /* the first core's row; the second's */

static void job(uint32_t rows)               /* the second core */
{
    uint32_t t0 = plat_ticks24(), y;
    for (y = rows; y-- > 0u && y > row_top;) {
        row_low = y;
        plat_cpu2_sync();
        lg_rows(y, y + 1u, 1, 1);
        plat_cpu2_sync();
    }
    c1_ticks[0] += plat_ticks24() - t0;
}

/* The same in rounds, every other row of each: while the start's wordmark goes out, whose bands take both cores in
 * between (scr_feed, intro_band) */
#define JOB_US 1500u                         /* a job about this long at most */
static uint32_t job_step;
static void job_round(uint32_t a)
{
    uint32_t t0 = plat_ticks24(), b = a + job_step;
    lg_rows(a, b < FB_H ? b : FB_H, 1, 2);
    c1_ticks[0] += plat_ticks24() - t0;
}

static void scr_feed(void);
static void scr_drain(void);
static struct {                              /* the start's wordmark (below, "the start") */
    uint8_t on, armed;                       /* going; this start's is still to come */
    uint8_t next;                            /* a picture for the letters is ready in pict[spare] */
    uint8_t ready;                           /* the next band is drawn */
    uint8_t live;                            /* the buffers' own pictures have begun */
    uint8_t told;                            /* its times went to the console */
    uint32_t t0, at;                         /* when it began, when this frame did (ticks) */
    uint32_t left, band, shot;               /* the frame's bands to send, the next one; the first screen's picture in it */
    lg_node_t node[3];                       /* the letters' own chain */
    uint32_t n, work, work_max, gap_max, met;   /* frames; drawing one (us), the most; the longest between two; those the
                                              * panel's refresh overtook */
} intro;
static void intro_feed(void);
static void intro_drain(void);

static void spare_free(void)                 /* before anything is drawn into the spare picture: if it is still going to
                                              * the screen (its buffer has a newer one already), the rest of it first */
{
    if (intro.left && intro.shot == spare)
        intro_drain();
    if (scr.left && scr.shot == spare)
        scr_drain();
#ifdef PLAT_HOST
    drawn[spare] = ++drawn_n;
#endif
}

static void draw_rounds(void)                /* a row a core first (the chain may just have become a heavy one), then up to
                                              * 3, as long as the last round took */
{
    uint32_t a, b, t;
    job_step = 2u;
    for (a = 0; a < FB_H; a = b) {
        int two = plat_cpu2_on() && plat_cpu2_run(job_round, a);
        b = a + job_step < FB_H ? a + job_step : FB_H;
        t = plat_ticks24();
        lg_rows(a, b, 0, two ? 2 : 1);
        if (two && c1_wait() != 0) {
            cpu2_dropped++;
            lg_rows(a, b, 1, 2);
        }
        t = (plat_ticks24() - t) / PLAT_TICKS_PER_US / (two ? job_step / 2u : job_step);   /* a row */
        job_step = 2u * (uint32_t)clamp((int32_t)(JOB_US / (t + 1u)), 1, 3);
        scr_feed();
    }
}

static void draw_rows(void)                  /* the picture lg_prepare has set up; nothing of it is left to do after */
{
    uint32_t y;
    int two;
    if (intro.on) {
        draw_rounds();
        return;
    }
    row_top = 0;
    row_low = FB_H;
    two = plat_cpu2_on() && plat_cpu2_run(job, FB_H);
    for (y = 0; y < (two ? row_low : FB_H); y++) {
        row_top = y;
        plat_cpu2_sync();
        lg_rows(y, y + 1u, 0, 1);
        scr_feed();
        plat_cpu2_sync();
    }
    if (two && c1_wait() != 0) {             /* given up: what it had, done or not */
        cpu2_dropped++;
        lg_rows(y, FB_H, 0, 1);
    }
}

static float frame_dt(void)                  /* seconds since the last frame (the host: its simulated time) */
{
#ifdef PLAT_HOST
    uint32_t now = plat_ms();
    float dt = (float)(now - last_ticks) * 1e-3f;
#else
    uint32_t now = plat_ticks24();
    float dt = (float)((now - last_ticks) / PLAT_TICKS_PER_US) * 1e-6f;
#endif
    last_ticks = now;
    return dt > 10.0f ? 10.0f : dt;
}

static float knob_at(const node_t *n, uint32_t k, const lg_param_t *q)   /* knob k now, in units: its list, its LFO on top;
                                              * its key on top of both */
{
    float lo = (float)q->lo, hi = (float)q->hi, v = n->cur[k], a, b;
    if (n->len[k])
        v += list_at(n, k);
    v = fm_clampf(v, lo, hi);
    if (n->lf[k]) {                          /* between its ends, as far as the knob goes */
        a = fm_clampf(v + (float)n->le[0][k], lo, hi);
        b = fm_clampf(v + (float)n->le[1][k], lo, hi);
        v = a + (b - a) * (0.5f + 0.5f * lfo_wave(n->lf[k], (beat + beat_off) / RATE_BEATS[n->lr[k]], n->id * 4u + k,
                                                  (int32_t)((float)BEATS / RATE_BEATS[n->lr[k]])));
    }
    a = key_level(n, k);
    if (a > 0.0f)                            /* (as far as the knob goes; back from there) */
        v += (fm_clampf(v + (float)n->to[k], lo, hi) - v) * a;
    return v;
}

static lg_node_t plan[LG_MAX];
static struct {                              /* what each buffer's picture, pict[cur[b]], was made from */
    uint32_t n;                              /* nodes; 0: not known */
    lg_node_t node[LG_MAX];
} made[LG_BUFS] PLAT_POOL;
#ifdef PLAT_HOST
static uint32_t kept_n;                      /* the simulator: pictures that were not made again */
#endif

static int as_made(uint32_t b, uint32_t n)   /* the plan makes the picture buffer b has: the same nodes, nothing moved, and
                                              * no buffer read (those change) */
{
    uint32_t i, k;
    if (made[b].n != n)
        return 0;
    for (i = 0; i < n; i++) {
        const lg_node_t *p = &plan[i], *q = &made[b].node[i];
        if (p->type != q->type || p->off != q->off || p->ph[0] != q->ph[0] || p->ph[1] != q->ph[1])
            return 0;
        if (p->type >= ND_O0 && p->type <= ND_O3)
            return 0;
        for (k = 0; k < LG_NP; k++)
            if (p->v[k] != q->v[k])
                return 0;
    }
    return 1;
}

static void buffer_step(uint32_t b, float dt, float move, int draw)   /* its knobs dt on, its movement `move` (seconds
                                              * both; below 0: back), and its picture drawn, or not */
{
    const uint8_t *bufs[LG_BUFS];
    float g = fm_minf(1.0f, dt * 16.0f);
    uint32_t i, k;
    for (i = 0; i < ch[b].n; i++) {
        node_t *n = &nodes[ch[b].ix[i]];
        const lg_def_t *d = lg_def(n->type);
        lg_node_t *e = &plan[i];
        e->type = n->type;
        e->off = (uint8_t)(node_off(n) || gate_off(n));
        e->ph[0] = n->ph[0];
        e->ph[1] = n->ph[1];
        for (k = 0; k < LG_NP; k++) {
            uint32_t kind = d->p[k].kind;
            e->v[k] = 0.0f;
            if (kind == PK_NONE)
                continue;
            if (kind == PK_INT || kind == PK_ENUM)
                n->cur[k] = (float)n->p[k];
            else                             /* a turned knob glides there, no steps in the picture */
                n->cur[k] += ((float)n->p[k] - n->cur[k]) * g;
            e->v[k] = lg_value(&d->p[k], knob_at(n, k, &d->p[k]));
        }
        lg_advance(e, move);                 /* (one that is off goes on moving, unseen) */
        n->ph[0] = e->ph[0];
        n->ph[1] = e->ph[1];
    }
    if (!draw)
        return;
    if (as_made(b, ch[b].n)) {
#ifdef PLAT_HOST
        kept_n++;
#endif
        return;
    }
    for (i = 0; i < LG_BUFS; i++)
        bufs[i] = pict[cur[i]];
    spare_free();
    k = (uint32_t)lg_prepare(plan, ch[b].n, pict[spare], bufs, gray);
    draw_rows();
    i = cur[b];
    cur[b] = spare;
    spare = i;
    gray = (gray & ~(1u << b)) | k << b;
    made[b].n = ch[b].n;
    for (i = 0; i < ch[b].n; i++)
        made[b].node[i] = plan[i];
}

static uint32_t bufs_read(uint32_t m)        /* bit b: buffer b is one of m, or read by one of these */
{
    uint32_t was = 0, b, i;
    while (m != was) {
        was = m;
        for (b = 0; b < LG_BUFS; b++)
            for (i = 0; was >> b & 1u && i < ch[b].n; i++) {
                uint32_t t = nodes[ch[b].ix[i]].type;
                if (t >= ND_O0 && t <= ND_O3)
                    m |= 1u << (t - ND_O0);
            }
    }
    return m;
}

static uint32_t buf_next(uint32_t todo)      /* which of these to draw now: the first; but those that were not in use before
                                              * them, what they read first: what is in their pictures is long gone */
{
    uint32_t b, late = todo & ~bufs_drawn, next = 0, least = LG_BUFS + 1u;
    for (b = 0; b < LG_BUFS; b++) {
        uint32_t reads = 0, m;
        if (!((late ? late : todo) >> b & 1u))
            continue;
        for (m = late ? bufs_read(1u << b) & late : 0; m; m &= m - 1u)
            reads++;
        if (reads < least) {
            least = reads;
            next = b;
        }
    }
    return next;
}

static uint32_t bufs_used(void) { return bufs_read(1u << ed | 1u << sent); }   /* shown, sent out, or read by those */

static void fx_still(int on)                 /* on: the picture that went out last goes on doing so, also when another
                                              * buffer is sent out meanwhile (REC, a slot loaded): that one takes it */
{
    uint32_t b, g;
    if (!on) {
        fx.still = PICT_NONE;
    } else if (fx.still == PICT_NONE) {
        fx.still = (uint8_t)cur[sent];
    } else if (cur[sent] != fx.still) {
        for (b = 0; b < LG_BUFS - 1u && cur[b] != fx.still; b++)
            ;
        cur[b] = cur[sent];
        cur[sent] = fx.still;
        made[b].n = made[sent].n = 0;        /* (each has the other's) */
        g = (gray >> b ^ gray >> sent) & 1u;
        gray ^= g << b | g << sent;
    }
}

static void fx_round(void)                   /* the beat of what goes out: 0 .. BEATS, as the true one */
{
    while (beat + fx.off < 0.0f)
        fx.off += (float)BEATS, fx.lap--;
    while (beat + fx.off >= (float)BEATS)
        fx.off -= (float)BEATS, fx.lap++;
}

static void time_of(int out)                 /* the lists and LFOs from here on: 1 as what goes out has them, 0 on the beat */
{
    beat_off = out ? fx.off : 0.0f;
    lap_off = out ? fx.lap : 0;
}

static int fx_roll(float was, int32_t was_lap, uint32_t out)   /* ROLL: 1 = just now back to where the press had it (the
                                              * buffers `out`), and past the line that did it. was, was_lap: the lists' beat
                                              * in the last picture */
{
    float lines = GRID(fx.v[FX_ROLL][0]);
    uint32_t i, b, line = (uint32_t)(beat * lines);
    int go = fx.on >> FX_ROLL & 1u, back = go && fx.roll && line != fx.roll_line;
    if (go && !fx.roll) {
        fx.from = was;
        fx.from_lap = was_lap;
        for (i = 0; i < NNODES; i++) {
            fx_from[i].who = nodes[i].id | (uint32_t)nodes[i].type << 16;
            fx_from[i].ph[0] = nodes[i].ph[0];
            fx_from[i].ph[1] = nodes[i].ph[1];
        }
    }
    fx.roll = (uint8_t)go;
    fx.roll_line = line;
    for (b = 0; back && b < LG_BUFS; b++)
        for (i = 0; out >> b & 1u && i < ch[b].n; i++) {
            uint32_t x = ch[b].ix[i];
            if (fx_from[x].who == (nodes[x].id | (uint32_t)nodes[x].type << 16)) {
                nodes[x].ph[0] = fx_from[x].ph[0];
                nodes[x].ph[1] = fx_from[x].ph[1];
            }
        }
    return back;
}

static int fx_stutter(void)                  /* STUTTER: 1 = between two lines, no new picture */
{
    uint32_t line = (uint32_t)(beat * GRID(fx.v[FX_STUTTER][0]));
    int go = fx.on >> FX_STUTTER & 1u, same = go && (!fx.stutter || line == fx.stutter_line);
    fx.stutter = (uint8_t)go;
    fx.stutter_line = line;
    return same;
}

static void make_frame(void)                 /* every buffer in use, once */
{
    float dt = frame_dt(), rate = fx_rate(), move, over, at = beat + fx.off, left = fx_freeze(dt),
          beats = ck.on ? ck_beats(dt, ck_now()) : fm_maxf(dt * (float)bpm10 * (1.0f / 600.0f) + beat_rest, 0.0f);
    uint32_t b, todo, m = bufs_used(), out = bufs_read(1u << sent), was = ld_to(LD_DRAW);
    int32_t at_lap = lap + fx.lap;
    int ice = fx.stopped, stutter;
    over = beat;
    beat += beats;                           /* (all of it: a save stops the pictures, not the beat) */
    beat_rest = beats - (beat - over);
    ck.beat_t = ck_now();
    if (beat >= (float)BEATS)
        beat -= (float)BEATS, lap++;
    dt = fm_minf(dt, 0.2f);
    if (!ice)                                /* (those it reads: slower with it, then on again, unseen) */
        rate *= left;
    move = dt * rate;
    if (fx_roll(at, at_lap, out)) {
        over = beat - (float)fx.roll_line / GRID(fx.v[FX_ROLL][0]);   /* (beats since that line) */
        fx.off = fx.from + over * rate - beat;
        fx.lap = fx.from_lap - lap;
        move = over * rate * 600.0f / (float)bpm10;
    } else if (rate == 1.0f && !fx.roll) {
        fx.off = 0.0f;
        fx.lap = 0;
    } else {
        fx.off += (beats + beat_cut) * (rate - 1.0f);
    }
    beat_cut = 0.0f;
    fx_round();
    stutter = fx_stutter();
    fx_still(ice || stutter);
    keys_step(dt);
    if (ice)
        m &= ~(1u << sent);
    for (todo = m; todo; todo &= ~(1u << b)) {
        b = buf_next(todo);
        time_of(out >> b & 1u);
        buffer_step(b, dt, out >> b & 1u ? move : dt, !(b == sent && stutter));
    }
    bufs_drawn = m | (ice ? bufs_drawn & 1u << sent : 0u);
    time_of(0);
    fx_picture();
    ld_to(was);
}

/* ------------------------------------------------------------------ screen --- */
static uint16_t band_px[240u * BAND] PLAT_POOL;   /* (between parts: a save's bytes) */
_Static_assert(sizeof band_px >= PATCH_MAX, "a save works in it");

static inline uint32_t px565(int32_t y, int32_t dr, int32_t dg, int32_t db)   /* swapped as the screen takes it */
{
    int32_t r = y + dr, g = y - dg, b = y + db;
    r = r < 0 ? 0 : r > 255 ? 255 : r;
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    b = b < 0 ? 0 : b > 255 ? 255 : b;
    return swap16((uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)));
}

/* The figures over the picture, the rates at its upper edge, the load at its lower one, each from the left as wide as it
 * is: as gray, two pixels a byte (ui_draw makes them once a second), 0 the picture, a quarter as bright, 1 C_HOT. On the
 * FM-1's screen alone: the pictures themselves, the camera's, have nothing of it */
enum { OVER_TOP, OVER_LOW, OVER_N };
static const uint8_t OVER_AT[OVER_N + 1] = {0, 12, 36};   /* their rows of over_px: so many at most */
#define OVER_H 36u
_Static_assert(OVER_H - 12u <= BAND, "each in one band");
#define C_HOT RGB(255, 64, 48)
static uint8_t over_px[240u * OVER_H / 2u] PLAT_POOL;
static struct {
    uint8_t w, h;                            /* now (w: even; 0 nothing) */
} over[OVER_N];
static void over_band(uint32_t e)            /* on the band it is in: the first, the last */
{
    const uint8_t *f = over_px + 120u * OVER_AT[e];
    uint16_t gr[16], *o = band_px + (e == OVER_LOW ? 240u * (BAND - over[e].h) : 0u);
    uint32_t i, x, y;
    for (i = 0; i < 16u; i++)
        gr[i] = swap16(i == 1u ? C_HOT : RGB(i * 17u, i * 17u, i * 17u));
    for (y = 0; y < over[e].h; y++, f += 120, o += 240)
        for (x = 0; x < over[e].w; x++) {
            uint32_t a = f[x / 2u] >> (x & 1u) * 4u & 15u;
            o[x] = a ? gr[a] : swap16((uint32_t)swap16(o[x]) >> 2 & 0x39E7u);
        }
}

static void pic_band(uint32_t b)             /* band b of the picture going out, 1.5 x (2 x 2 pixels as 3 x 3), to the screen */
{
    const uint8_t *y0 = pict[scr.shot] + b * 30u * FB_W, *c0 = y0 + FB_N;
    uint32_t r, x;
    for (r = 0; r < 30u; r += 2u, y0 += 2u * FB_W, c0 += 2u * FB_W) {
        uint16_t *o0 = band_px + (r / 2u * 3u) * 240u, *o1 = o0 + 240u, *o2 = o1 + 240u;
        const uint8_t *y1, *c1;
        if (fx_lcd.on && r % 6u == 0u) {     /* (six rows at a time) */
            y0 = OUT_TMP;
            c0 = y0 + 6u * FB_W;
            lg_out_rows(&fx_lcd, pict[scr.shot], b * 30u + r, 6u, OUT_TMP);
        }
        y1 = y0 + FB_W;
        c1 = c0 + FB_W;
        for (x = 0; x < FB_W; x += 2u, o0 += 3, o1 += 3, o2 += 3) {
            int32_t cb = c0[x] - 128, cr = c0[x + 1u] - 128, dr = 359 * cr >> 8, dg = (88 * cb + 183 * cr) >> 8,
                    db = 454 * cb >> 8;
            o0[0] = o0[1] = o1[0] = o1[1] = (uint16_t)px565(y0[x], dr, dg, db);
            o0[2] = o1[2] = (uint16_t)px565(y0[x + 1u], dr, dg, db);
            cb = c1[x] - 128;
            cr = c1[x + 1u] - 128;
            dr = 359 * cr >> 8;
            dg = (88 * cb + 183 * cr) >> 8;
            db = 454 * cb >> 8;
            o2[0] = o2[1] = (uint16_t)px565(y1[x], dr, dg, db);
            o2[2] = (uint16_t)px565(y1[x + 1u], dr, dg, db);
        }
    }
    if (b != 1u)
        over_band(b ? OVER_LOW : OVER_TOP);
    lcd_blit(0, b * BAND, 240, BAND, band_px);
}

static void ui_draw(uint32_t part);

static uint16_t *ui_copy;                    /* set: the panel's parts go there (240 x 105), not to the screen */
#ifdef PLAT_HOST
static uint16_t ui_shown[240u * (240u - PIC_H)];   /* the panel as it was sent, for panel_check */
#endif
static void ui_blit(uint32_t y)              /* the canvas, one of them, at row y of the panel */
{
    uint32_t i;
    if (!ui_copy) {
#ifdef PLAT_HOST
        memcpy(&ui_shown[y * 240u], cv_px, 2u * cv_w * cv_h);
#endif
        cv_blit(0, PIC_H + y);
        return;
    }
    for (i = 0; i < cv_w * cv_h; i++)
        ui_copy[y * 240u + i] = cv_px[i];
}

#ifdef PLAT_HOST
static struct {
    uint8_t intro;                           /* `splash 1`: every start begins with the wordmark, as the FM-1's */
    uint32_t lcd_ms, lcd_until;              /* `slowlcd MS`: the screen busy this long after each part */
    uint8_t figures;                         /* `figures`: the load's and the rates' stay as given */
    uint8_t unfree;                          /* a pass of the main loop ended in something (ld_to not put back) */
    uint8_t nocam;                           /* `cam 0`: no app has the camera open */
    uint32_t slips, idle;                    /* undo_check's */
    uint32_t keylights, keylit;              /* the keys with a light now; in full (lights) */
    uint32_t stale, look;                    /* panel_check's; when it looked last */
    uint32_t shot, mixed;                    /* the picture whose first band went; bands of another one after it (or
                                              * with other effects) */
    uint32_t shot_fx;
    uint8_t hold_on;                         /* `hold MS`: since when, until when */
    uint32_t hold_from, hold_until;
} sim;
static void sim_sent(void)
{
    uint32_t now = plat_ms();
    sim.lcd_until = ((int32_t)(sim.lcd_until - now) > 0 ? sim.lcd_until : now) + sim.lcd_ms;
}
#else
#define sim_sent() ((void)0)
#endif

static int lcd_free(void)                    /* the screen has taken the last part */
{
#ifdef PLAT_HOST
    if (sim.lcd_ms && (int32_t)(plat_ms() - sim.lcd_until) < 0)
        return 0;
#endif
    return lcd_idle();
}

static int cam_on(void)
{
#ifdef PLAT_HOST
    if (sim.nocam)
        return 0;
#endif
    return plat_video_on();
}

static int bars_move(void);

/* The panel refreshes itself 60 times a second, whatever is being written: a refresh that overtakes a picture on its way
 * shows the new one above that row and the last one below it, a step in anything that moves sideways. A row takes the
 * panel ~48 us and the wire ~87 us, so a picture begun just after the refresh has passed its first row stays behind it,
 * and is all there before the next one comes down: no step. Where the refresh is, the panel says when asked
 * (lcd_scanline); if it does not, a picture goes when it is ready */
#define T_US(us) ((us) * PLAT_TICKS_PER_US)
#define BAND_T T_US(3950u)                   /* a band on the wire (21,600 B at ~44 MHz) */
static struct {
    uint8_t ok;                              /* the panel says where its refresh is */
    uint8_t waits;                           /* a picture waits for its moment */
    uint32_t rows;                           /* a picture's rows: PIC_H (the start's: all 240) */
    uint32_t row_t, full_t;                  /* a row, a refresh (ticks) */
    uint32_t wait_t, next_t;                 /* waiting since; until the next good moment */
    uint32_t t0, w;                          /* a picture's first band: when; first to last row, the most lately */
    int32_t since;                           /* that: after the refresh began (-1 unknown) */
    uint32_t n, clean, late, w_max, w_sum;   /* this second's pictures: no refresh met, sent after waiting in vain */
    uint32_t met;                            /* pictures a refresh overtook, in all */
} pan;

static uint32_t pan_ticks(void)
{
#ifdef PLAT_HOST
    return T_US(plat_ms() * 1000u);          /* (its simulated time) */
#else
    return plat_ticks24();
#endif
}

static int32_t pan_since(void)               /* ticks since the refresh began at the top; -1: not known */
{
    if (!pan.ok)
        return -1;
#ifdef PLAT_HOST
    return (int32_t)(pan_ticks() % pan.full_t);
#else
    {
        uint32_t t = lcd_scanline() * pan.row_t;
        return t <= pan.full_t + T_US(500u) ? (int32_t)t : -1;
    }
#endif
}

static int pan_clean(int32_t since, uint32_t w)   /* a picture begun then, w long: no refresh passes it */
{
    int32_t from = (int32_t)(16u * pan.row_t), to = (int32_t)(pan.full_t + (pan.rows - 1u) * pan.row_t - w);
    return (since >= from && since <= to) || since + (int32_t)pan.full_t <= to;   /* (from: a porch before row 0) */
}

static int pan_wait(void)                    /* 1: not now (next_t: the time until it is) */
{
    uint32_t now = pan_ticks(), w = pan.w + T_US(700u), most = pan.full_t + (pan.rows - 16u) * pan.row_t - T_US(2000u);
    int32_t s = pan_since();
    pan.since = s;
    if (s < 0)
        return 0;
    if (pan_clean(s, w < most ? w : most)) { /* (at least 2 ms to begin in) */
        pan.waits = 0;
        return 0;
    }
    if (!pan.waits) {
        pan.waits = 1;
        pan.wait_t = now;
    } else if (now - pan.wait_t > pan.full_t * 3u / 2u) {
        pan.waits = 0;
        pan.late++;
        return 0;
    }
    pan.next_t = ((uint32_t)s < 16u * pan.row_t ? 0u : pan.full_t) + 16u * pan.row_t - (uint32_t)s;
    return 1;
}

static void scr_band(void)                   /* the picture's next band (the screen has taken the last part) */
{
    uint32_t now = pan_ticks(), was;
#ifdef PLAT_HOST
    if (sim.lcd_ms && (int32_t)(sim.lcd_until - plat_ms()) > 0)
        now = T_US(sim.lcd_until * 1000u);   /* (scr_drain: no time goes by) */
    if (!scr.band) {
        sim.shot = drawn[scr.shot];
        sim.shot_fx = crc32((const uint8_t *)&fx_lcd, sizeof fx_lcd);
    }
    sim.mixed += drawn[scr.shot] != sim.shot || sim.shot_fx != crc32((const uint8_t *)&fx_lcd, sizeof fx_lcd);
#endif
    if (!scr.band)
        pan.t0 = now;
    was = ld_to(LD_SCREEN);
    pic_band(scr.band++);
    ld_to(was);
    if (!--scr.left) {                       /* (its last band is on the wire from here) */
#ifndef PLAT_HOST
        now = pan_ticks();
#endif
        uint32_t w = now - pan.t0 + BAND_T;
        pan.w = w > pan.w ? w : pan.w - (pan.w - w) / 16u;
        pan.w_max = w > pan.w_max ? w : pan.w_max;
        pan.w_sum += w / PLAT_TICKS_PER_US;
        pan.n++;
        if (pan.since >= 0 && pan_clean(pan.since, w))
            pan.clean++;
        else
            pan.met += pan.since >= 0;
    }
    scr.bands++;
    sim_sent();
}

static void scr_drain(void)                  /* the rest of the picture, waiting for the screen */
{
    while (scr.left) {
        uint32_t was = ld_to(LD_WAIT);
        while (!lcd_idle())                  /* (not lcd_free: the simulator's time stands still here) */
            ;
        ld_to(was);
        scr_band();
    }
}

static void scr_feed(void)                   /* one part to the screen, if it has taken the last: the rest of the
                                              * picture, else a panel row that changed, else a new picture's first band
                                              * (as soon as it may: the panel while it may not) */
{
    uint32_t p;
    if (intro.on) {
        intro_feed();
        return;
    }
    if (!lcd_free() || ((sl.job || show.keep) && !scr.left))   /* (a save waits for band_px) */
        return;
    if (scr.left) {
        scr_band();
        return;
    }
    if (scr.fresh && (!(scr.ui_dirty & UI_ALL) || scr.ui_run >= 3u || pan.ok)) {
        if (!pan_wait()) {
            scr.fresh = 0;
            scr.left = 3u;
            scr.band = 0;
            scr.shot = cur[shown()];
            if (shown() == sent)             /* (as the picture itself: the same for its three bands) */
                lg_out_set(&fx_lcd, &fx_now);
            else
                fx_lcd.on = 0;
            scr.ui_run = 0;
            scr_band();
            return;
        }
        if (pan.next_t < T_US(6500u))        /* (the knobs' part takes 5.5 ms) */
            return;
    }
    if (scr.ui_dirty & UI_BARS && (scr.ui_dirty & UI_KNOBS || !bars_move()))
        scr.ui_dirty &= ~(uint32_t)UI_BARS;
    for (p = 1u; p <= UI_OVER; p <<= 1)
        if (scr.ui_dirty & p) {
            uint32_t was = ld_to(LD_SCREEN);
            scr.ui_dirty &= ~p;
            ui_draw(p);
            ld_to(was);
            scr.ui_run++;                    /* (three in a row: the next picture before more) */
            sim_sent();
            return;
        }
}

#ifndef PLAT_HOST
#define PAN_N 256u
#define PAN_STEP T_US(300u)
static int pan_look(void)                    /* where the refresh is, every 300 us, 77 ms of it: its rows climb evenly and
                                              * start again -> how long a row and a refresh take. 0: they do not */
{
    uint16_t *at = band_px, *when = band_px + PAN_N;   /* (when: 4 us each; something may hold a look up) */
    uint32_t i, t0, t, top = 0, sum = 0, time = 0, good = 0, wraps = 0, again = 0;
    float first = 0.0f, last = 0.0f, row;
    lcd_sync();                              /* (band_px may still be going out) */
    t0 = plat_ticks24();
    for (i = 0; i < PAN_N; i++) {
        while ((t = plat_ticks24() - t0) < i * PAN_STEP)
            ;
        if (t > T_US(200000u))
            return 0;                        /* (it hangs) */
        at[i] = (uint16_t)lcd_scanline();
        when[i] = (uint16_t)(t / T_US(4u));
    }
    for (i = 0; i < PAN_N; i++) {
        top = at[i] > top ? at[i] : top;
        if (i && at[i - 1u] && at[i] > at[i - 1u] && at[i] - at[i - 1u] <= 12) {
            sum += (uint32_t)(at[i] - at[i - 1u]);
            time += (uint32_t)(when[i] - when[i - 1u]);
            good++;
        }
    }
    if (top < 280u || top > 420u || good < PAN_N * 7u / 10u)
        return 0;
    row = (float)(time * T_US(4u)) / (float)sum;
    for (i = 1u; i < PAN_N; i++) {
        if (at[i] + 100u < at[i - 1u])
            again = 1;                       /* it began again (1 for ~1.2 ms, then where it is) */
        if (again && at[i] >= 20u) {         /* that many rows before this look */
            again = 0;
            last = (float)(when[i] * T_US(4u)) - (float)at[i] * row;
            if (!wraps++)
                first = last;
        }
    }
    if (wraps < 3u)
        return 0;
    pan.row_t = (uint32_t)row;
    pan.full_t = (uint32_t)((last - first) / (float)(wraps - 1u));
    t = pan.full_t / pan.row_t;              /* (rows a refresh: as many as it counts to, and a little) */
    return pan.full_t > T_US(10000u) && pan.full_t < T_US(30000u) && t + 4u > top && t < top + 30u;
}
#endif

static void pan_find(void)                   /* at the start: does the panel say where its refresh is */
{
#ifndef PLAT_HOST
    uint32_t go;
    for (go = 0; go < 3u && !pan.ok; go++)
        pan.ok = (uint8_t)pan_look();
#endif
    if (!pan.ok) {                           /* (the host's `refresh`; an FM-1's: 16.64 ms, 344 rows) */
        pan.full_t = T_US(16643u);
        pan.row_t = pan.full_t / 344u;
    }
    pan.w = T_US(13000u);
    pan.rows = PIC_H;
}

/* -------------------------------------------------------------------- text --- */
static void put_uint(char **p, uint32_t v)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *(*p)++ = t[--n];
}
static void put_int(char **p, int32_t v)
{
    if (v < 0) {
        *(*p)++ = '-';
        v = -v;
    }
    put_uint(p, (uint32_t)v);
}
static void put_str(char **p, const char *s)
{
    while (*s)
        *(*p)++ = *s++;
}
static void put_tenths(char **p, uint32_t v)
{
    put_uint(p, v / 10u);
    *(*p)++ = '.';
    put_uint(p, v % 10u);
}

/* the console (a USB serial port): lines wait here until it takes them */
#ifndef PLAT_HOST
static char out_buf[2048];
static uint32_t out_w, out_r;
#endif
static void out_line(const char *s)
{
#ifdef PLAT_HOST
    printf("  > %s\n", s);
#else
    for (; *s; s++)
        if (out_w - out_r < sizeof out_buf - 2u)
            out_buf[out_w++ % sizeof out_buf] = *s;
    out_buf[out_w++ % sizeof out_buf] = '\r';
    out_buf[out_w++ % sizeof out_buf] = '\n';
#endif
}
static void out_flush(void)
{
#ifndef PLAT_HOST
    if (!plat_console_open()) {
        out_r = out_w;
        return;
    }
    while (out_r != out_w && plat_console_room()) {
        plat_console_write(&out_buf[out_r % sizeof out_buf], 1);
        out_r++;
    }
#endif
}

/* ------------------------------------------------------------------- panel --- */
static const char *const BUF_NAME[LG_BUFS] = {"o0", "o1", "o2", "o3"};

static void put_value(char **p, const lg_param_t *q, int32_t u)   /* as hydra would write it: 60.0, 0.30, 20 */
{
    uint32_t m = (uint32_t)(u < 0 ? -u : u), one = (uint32_t)q->per;
    if (q->kind == PK_ENUM) {
        put_str(p, q->names[u]);
        return;
    }
    if (u < 0)
        *(*p)++ = '-';
    put_uint(p, m / one);
    if (one > 1u)
        *(*p)++ = '.';
    while (one > 1u) {
        m %= one;
        one /= 10u;
        *(*p)++ = (char)('0' + m / one);
    }
}

/* What moves a knob by itself, each its own colour wherever it shows: the marks in the chain, the knobs, the page's tag */
#define C_ENV RGB(176, 132, 255)
#define C_LFO RGB(72, 224, 112)
#define C_SEQ RGB(255, 96, 176)
#define C_KEY RGB(90, 200, 255)          /* a button's name in a hint: nothing else on the panel is blue (amber: what is
                                              * chosen, the nodes) */
static int32_t cv_hint(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* what a button does:
                                              * the button's name, between [ and ], in its own colour, all else in c */
{
    uint16_t now = c;
    for (; *s; s++) {
        char t[2] = {*s, 0};
        if (*s == '[')
            now = C_KEY;
        else if (*s == ']')
            now = c;
        else
            x = cv_text(x, y, f, t, now);
    }
    return x;
}

static int32_t hint_w(const felucca_font_t *f, const char *s)
{
    int32_t w = 0;
    for (; *s; s++) {
        char t[2] = {*s, 0};
        if (*s != '[' && *s != ']')
            w += text_w(f, t);
    }
    return w;
}

/* Which nodes do nothing now, as one that is off takes them out: itself, a branch with the node that takes it. For each
 * the place of that node (of the outermost), LG_MAX for one that works */
static void cut_by(const chain_t *c, uint8_t *by)
{
    uint32_t i, k, a;
    for (i = 0; i < c->n; i++)
        by[i] = LG_MAX;
    for (i = c->n; i-- > 0;)
        if (node_off(&nodes[c->ix[i]]) && by[i] == LG_MAX) {
            a = i;
            if (LG_BINARY(nodes[c->ix[i]].type))
                stack_at(c, i - 1u, &a);
            for (k = a; k <= i; k++)
                by[k] = (uint8_t)i;
        }
}

static const char *page_name(void)           /* the page in the knobs' place; the home screen has none */
{
    switch (ui.face) {
    case FACE_LFO: return "LFO";
    case FACE_SEQ: return "SEQ";
    case FACE_ENV: return "ENV";
    case FACE_SLOTS: return "SLOTS";
    case FACE_SHOW: return "DISPLAY";
    case FACE_FX: return "FX";
    default: return 0;
    }
}

static uint16_t page_c(void)                 /* its tag: the colour of what it is about */
{
    return ui.face == FACE_LFO ? C_LFO : ui.face == FACE_SEQ ? C_SEQ : ui.face == FACE_ENV ? C_ENV : C_WHITE;
}

static int32_t head_tag(int32_t x, const char *s, uint16_t box, uint16_t in, uint16_t c)   /* a word in a box; -> its end */
{
    int32_t w = text_w(&FONT_XS, s) + 8;
    cv_rect(x, 3, w, 13, box);               /* (clear of the marks over the nodes below) */
    if (in != box)
        cv_rect(x + 1, 4, w - 2, 11, in);
    cv_text(x + 4, 2, &FONT_XS, s, c);
    return x + w;
}

static void draw_head(void)                  /* y 135..152: the buffer, the page (page_c), what is focused, what to press
                                              * (or a word), the tempo. The slots' and the display's pages are about no
                                              * buffer: without it */
{
    char t[24], *p = t, off[32];
    const node_t *n = node_at(ch[ed].focus);
    const lg_def_t *d = lg_def(pick.mode ? pick.group << 4 | pick.k : n->type);
    const char *page = page_name(), *name = d->name, *hint = 0;
    const felucca_font_t *f = &FONT_T;
    uint16_t hc = C_GRAY;
    uint32_t b = shown();
    int32_t x = 0, end;
    int wide = ui.face == FACE_SLOTS;        /* (the tempo gives way) */
    int edit = plat_buttons() >> B_EDIT & 1u && !AWAY(ui.face);
    cv_begin(240, HEAD_H, C_BLACK);
    if (!wide)                               /* (filled: this is what goes out) */
        x = head_tag(3, BUF_NAME[b], b == sent ? C_HI : C_DIM, b == sent ? C_HI : C_BLACK, b == sent ? C_BLACK : C_GRAY);
    if (page && !(ui.msg && x + 17 + text_w(&FONT_XS, page) + hint_w(&FONT_XS, ui.msg) > 239))
        x = head_tag(x + 3, page, page_c(), page_c(), C_BLACK);
    x += 6;
    if (ui.msg) {
        cv_hint(x, 2, &FONT_XS, ui.msg, C_HI);
        ui_blit(0);
        return;
    }
    put_tenths(&p, bpm10);
    *p = 0;
    end = wide ? 239 : 235 - text_w(&FONT_XS, t);
    if (!wide) {
        cv_text(end, 2, &FONT_XS, t, C_GRAY);
        end -= 4;
    }
    if (edit) {
        name = 0;
        hint = back.ok ? "[OCT-] GOES BACK" : "[OCT-] UNDO   [OCT+] REDO";
        f = &FONT_XS;
    } else if (ui.face == FACE_SLOTS) {
        name = 0;
        if (sl.ask) {
            _Static_assert(sizeof "DELETE 1?   [OCT-] AGAIN" <= sizeof off, "the question fits");
            p = off;
            put_str(&p, "DELETE ");
            put_uint(&p, sl.sel + 1u);
            put_str(&p, "?   [OCT-] AGAIN");
            *p = 0;
            hint = off;
            f = &FONT_XS;
            hc = C_WHITE;
        } else {
            hint = sl.sel == SEL_NEW      ? "[OCT+] START OVER   [HOME] CLOSE   [GLO] DISPLAY"
                   : slot_empty(sl.sel) ? "[OCT+] START OVER   [SAVE]   [GLO] DISPLAY"
                                        : "[OCT+] LOAD   [SAVE]   [OCT-] DELETE   [GLO] DISPLAY";
        }
    } else if (ui.face == FACE_SHOW) {
        name = 0;
        hint = "[GLO] SLOTS   [HOME] CLOSE";
    } else if (ui.face == FACE_FX) {
        name = 0;
        hint = "HOLD A [KEY]   [ALGORITHM] CHOOSE";
    } else if (pick.mode) {
        hint = "[OCT+] TAKE IT";
    } else if (ui.gap) {
        name = "ADD HERE";
        hint = "[ALGORITHM] CHOOSE";
    } else {
        uint8_t by[LG_MAX];
        cut_by(&ch[ed], by);
        if (by[ch[ed].focus] != LG_MAX && !(ui.face == FACE_ENV && ui.whole && by[ch[ed].focus] == ch[ed].focus)) {
                                             /* (turning its knobs shows nothing) */
            p = off;
            put_str(&p, "OFF");
            if (by[ch[ed].focus] != ch[ed].focus) {
                put_str(&p, " BY ");
                put_str(&p, lg_def(node_at(by[ch[ed].focus])->type)->tag);
            }
            *p = 0;
            hint = off;
            f = &FONT_XS;
            hc = C_HI;
        } else if (ui.face == FACE_SEQ && !ui.tempo) {
            hint = seq_len(n) ? "[OCT+] [OCT-] LENGTH" : ui.whole ? "PRESS A [KEY]: A STEP" : "HOLD A [KEY]: A STEP";
        } else if (ui.face == FACE_LFO && !ui.tempo) {
            hint = n->lf[ui.target] ? "[OCT-] REMOVE" : 0;
        } else if (ui.face == FACE_ENV && !ui.tempo) {
            hint = (ui.whole ? n->oky : knob_key(n, ui.target)) ? "[OCT-] REMOVE" : "PRESS [OP1] [OP2] OR [OP3]";
        }
    }
    if (name) {                              /* (too long with what follows: its short name) */
        if (hint && name == d->name && x + text_w(&FONT_XS, name) + 6 + hint_w(f, hint) > end)
            name = d->tag;
        x = cv_text(x, 2, &FONT_XS, name, C_WHITE) + 6;
    }
    if (hint && x + hint_w(f, hint) <= end) {
        cv_hint(x, f == &FONT_T ? 3 : 2, f, hint, hc);
        x += hint_w(f, hint) + 4;
    }
    if (ck.on && !wide && x + text_w(&FONT_T, "MIDI") <= end)   /* the tempo is a clock's (where there is room) */
        cv_text(end - text_w(&FONT_T, "MIDI"), 3, &FONT_T, "MIDI", C_GRAY);
    ui_blit(0);
}

static uint32_t movers(const node_t *n)      /* bit 0: a key moves something in it, 1: an LFO, 2: a list */
{
    uint32_t k, m = (((uint32_t)n->ky | n->oky) != 0u) | (n->glen ? 4u : 0u);
    for (k = 0; k < LG_NP; k++)
        m |= (n->lf[k] ? 2u : 0u) | (n->len[k] ? 4u : 0u);
    return m;
}

#define TILE_Y 3                             /* a node's box: what moves in it is marked right on top of it */
#define TILE_H 14
#define TILE_GAP 3                           /* to the next one */
static void draw_chain(void)                 /* y 153..176: the chain, the focus kept in sight; a line under each branch, one
                                              * through whatever is off (a branch: all of it) */
{
    const chain_t *c = &ch[shown()];
    uint32_t n, at = c->focus, ins, plus = LG_MAX + 2u, i, k, s, fxs = ui.face == FACE_FX;   /* fxs: the chain the effects
                                              * are over, only to look at: no focus, no place */
    int32_t x[LG_MAX + 2u], off, w;
    uint8_t by[LG_MAX];
#define NODE_AT(i) (&nodes[c->ix[i]])
    cut_by(c, by);
    ins = fxs ? 0 : pick.mode == PICK_ADD ? pick.group != GR_SOURCE : !pick.mode && ui.gap;   /* a place between the nodes: the
                                              * kind picked, or empty (+) */
    if (ins)
        at++;
    else if (pick.mode == PICK_ADD)
        stack_at(c, c->focus, &at);          /* (a source: it takes that one's place) */
    n = c->n + ins;
    if (!pick.mode && !fxs)
        plus = ui.gap ? at : n++;            /* (no empty place open: the end's, dim) */
    cv_begin(240, CHAIN_H, C_BLACK);
    x[0] = 0;
    for (i = 0; i < n; i++) {                /* how long it is, where the focus is */
        const char *tag = i == plus ? "+" : lg_def(pick.mode && i == at ? pick.group << 4 | pick.k
                                                                        : NODE_AT(i - (ins && i > at))->type)->tag;
        x[i + 1u] = x[i] + text_w(&FONT_XS, tag) + 5 + TILE_GAP;
    }
    w = x[n] - TILE_GAP;
    off = w <= 234 ? 3 : clamp(120 - (x[at] + x[at + 1u]) / 2, 237 - w, 3);
    for (i = 0; i < n; i++) {
        int cand = pick.mode && i == at, on = i == at && !pick.mode && !fxs;
        const node_t *d = cand || i == plus ? 0 : NODE_AT(i - (ins && i > at));
        const char *tag = i == plus ? "+" : lg_def(cand ? pick.group << 4 | pick.k : d->type)->tag;
        int32_t a = off + x[i];
        int dead = d && by[i - (ins && i > at)] != LG_MAX;
        w = x[i + 1u] - x[i] - TILE_GAP;
        if (a + w <= 0 || a >= 240)
            continue;
        if (cand) {                          /* being picked: an outline, not in the picture yet */
            cv_rect(a, TILE_Y, w, TILE_H + 1, C_WHITE);
            cv_rect(a + 1, TILE_Y + 1, w - 2, TILE_H - 1, C_BLACK);
            cv_text(a + 3, 2, &FONT_XS, tag, C_WHITE);
            continue;
        }
        if (i == plus) {
            cv_rect(a, TILE_Y, w, TILE_H, on ? C_HI : C_BLACK);
            cv_text(a + 3, 2, &FONT_XS, tag, on ? C_BLACK : C_DIM);
            continue;
        }
        cv_rect(a, TILE_Y, w, TILE_H, dead ? C_BLACK : on ? C_HI : C_LINE);
        cv_text(a + 3, 2, &FONT_XS, tag, on ? dead ? C_HI : C_BLACK : dead ? C_DIM : LG_GROUP(d->type) == GR_SOURCE ? C_WHITE
                                                                                                  : C_AMB);
        if (dead && on)
            cv_rect(a, TILE_Y + TILE_H, w, 1, C_HI);
    }
    for (i = 0; i < c->n; i++) {             /* off: one line through all that is out with it */
        uint32_t p = i + (ins && i >= at), more = i && by[i - 1u] == by[i];
        int32_t a = off + x[p] + (!more ? 1 : ins && i == at ? 0 : -1 - TILE_GAP);   /* (from the one before; not over a place) */
        if (by[i] == LG_MAX || (pick.mode && p == at))
            continue;
        cv_rect(a, TILE_Y + TILE_H / 2, off + x[p + 1u] - 1 - TILE_GAP - a, 1, C_DIM);
        if (p == at && !pick.mode && !fxs && !ui.gap)
            cv_rect(off + x[p] + 1, TILE_Y + TILE_H / 2, x[p + 1u] - x[p] - 2 - TILE_GAP, 1, C_HI);
    }
    for (i = 0; i < c->n; i++) {             /* what moves in it, over it, each its place at the right end: a
                                              * key, an LFO, a list */
        static const uint16_t MARK[2][3] = {{C_ENV, C_LFO, C_SEQ}, {RGB(88, 66, 128), RGB(36, 112, 56), RGB(128, 48, 88)}};
        uint32_t p = i + (ins && i >= at), has = movers(NODE_AT(i));
        for (k = 0; k < 3u; k++)
            if (has >> k & 1u && !(pick.mode && p == at))
                cv_rect(off + x[p + 1u] - TILE_GAP - 11 + (int32_t)k * 4, 0, 3, 3, MARK[by[i] != LG_MAX][k]);
    }
    for (i = 1; i < c->n; i++) {             /* the branches */
        uint32_t deep = LG_BINARY(NODE_AT(i)->type) ? stack_at(c, i, 0) : 0u, p, q;
        if (!deep)
            continue;
        stack_at(c, i - 1u, &s);
        p = s + (ins && s >= at);
        q = i + (ins && i >= at);
        k = !fxs && c->focus >= s && (ins ? c->focus < i : c->focus <= i);   /* (a new node here would be in it) */
        cv_rect(off + x[p], 16 + (int32_t)deep * 2, x[q + 1u] - x[p] - TILE_GAP, 1, k ? C_HI : by[i] != LG_MAX ? C_DIM : C_GRAY);
    }
    ui_blit(HEAD_H);
#undef NODE_AT
}

static void knob_cell(uint32_t k, const char *name, const char *val)
{
    int32_t x = (int32_t)k * 60 + 4;
    cv_text(x, 13, &FONT_XS, name, C_GRAY);
    if (text_w(&FONT_S, val) > 55)
        cv_text(x, 34, &FONT_XS, val, C_WHITE);
    else
        cv_text(x, 29, &FONT_S, val, C_WHITE);
}

static int32_t knob_near(const node_t *n, uint32_t k, int32_t far)   /* the value that far from knob k, as far as it goes */
{
    const lg_param_t *q = &lg_def(n->type)->p[k];
    return clamp((int32_t)n->p[k] + far, q->lo, q->hi);
}
static int32_t step_at(const node_t *n, uint32_t k, uint32_t i) { return knob_near(n, k, n->step[k][i]); }
static int32_t bar_px(const lg_param_t *q, float u, int32_t w) { return (int32_t)(lg_place(q, u) * (float)w + 0.5f); }

/* The knobs' bars, y 56..59 of the panel's last part, a strip of their own: a knob an LFO moves shows the stretch
 * between its ends and, as a point, where it is now, so the strip is sent again and again while the rest stays */
#define BARS_Y 56
static void draw_bar(const node_t *n, uint32_t k, int32_t x, int32_t w, int32_t y)
{
    const lg_param_t *q = &lg_def(n->type)->p[k];
    int32_t a, b;
    cv_rect(x, y + 1, w, 2, C_LINE);
    if (!n->lf[k]) {
        cv_rect(x, y + 1, bar_px(q, (float)n->p[k], w), 2, C_HI);
        return;
    }
    a = bar_px(q, (float)knob_near(n, k, n->le[0][k]), w);
    b = bar_px(q, (float)knob_near(n, k, n->le[1][k]), w);
    cv_rect(x + (a < b ? a : b), y + 1, (a < b ? b - a : a - b) + 1, 2, C_LFO);
    a = bar_px(q, knob_at(n, k, q), w - 3);
    cv_rect(x + a, y, 3, 4, C_WHITE);
}

static void draw_bars(int32_t y)
{
    const node_t *n = node_at(ch[ed].focus);
    uint32_t k, i, nk = nknobs(n->type);
    if (ui.face == FACE_ENV) {               /* the way to TO, and where it is now */
        const lg_param_t *q = &lg_def(n->type)->p[ui.target];
        int32_t a, b;
        k = ui.whole ? n->oky : knob_key(n, ui.target);
        cv_rect(4, y + 1, 52, 2, C_LINE);
        cv_rect(4, y + 1, (int32_t)(k * 52u / NKEY), 2, C_HI);
        if (ui.whole || !k)
            return;
        cv_rect(64, y + 1, 52, 2, C_LINE);
        cv_rect(64, y + 1, (int32_t)(decay_of(n, ui.target) * 52u / DECAY_MAX), 2, C_HI);
        a = bar_px(q, (float)n->p[ui.target], 112);
        b = bar_px(q, (float)knob_near(n, ui.target, n->to[ui.target]), 112);
        cv_rect(124, y + 1, 112, 2, C_LINE);
        cv_rect(124 + (a < b ? a : b), y + 1, (a < b ? b - a : a - b) + 1, 2, C_ENV);
        cv_rect(124 + bar_px(q, knob_at(n, ui.target, q), 109), y, 3, 4, C_WHITE);
        return;
    }
    if (ui.face == FACE_LFO) {
        cv_rect(4, y + 1, 52, 2, C_LINE);
        cv_rect(4, y + 1, (int32_t)(n->lf[ui.target] * 52u / (LF_N - 1u)), 2, C_HI);
        cv_rect(64, y + 1, 52, 2, C_LINE);
        cv_rect(64, y + 1, (int32_t)(order_at(RATE_ORDER, n->lr[ui.target]) * 52u / (NRATE - 1u)), 2, C_HI);
        draw_bar(n, ui.target, 124, 112, y);
        return;
    }
    for (k = 0; k < nk; k++) {
        int32_t x = (int32_t)k * 60 + 4;
        if (!n->len[k])
            draw_bar(n, k, x, 52, y);
        for (i = 0; i < n->len[k]; i++) {    /* a list: its steps, up from below the strip's end (the strip: their feet) */
            int32_t a = (int32_t)(i * 52u / n->len[k]), h = 2 + bar_px(&lg_def(n->type)->p[k], (float)step_at(n, k, i), 12);
            cv_rect(x + a, y + 5 - h, (int32_t)((i + 1u) * 52u / n->len[k]) - a - 1, h, C_SEQ);
        }
    }
}

static int bars_move(void)                   /* 1: the strip is on the screen, and an LFO in it */
{
    const node_t *n = node_at(ch[ed].focus);
    uint32_t k;
    if (ui.tempo || pick.mode || ui.gap)
        return 0;
    if (ui.face == FACE_LFO)
        return n->lf[ui.target] != LF_OFF;
    if (ui.face == FACE_ENV)
        return !ui.whole && knob_key(n, ui.target);
    for (k = 0; k < LG_NP; k++)
        if (n->lf[k] && !n->len[k])
            return ui.face == FACE_KNOBS;
    return 0;
}

/* A name that rises to the right from (x, y), the foot of its first letter: `rise` 16ths of a row a column, the letters
 * upright. On `bg` (black: none) a row or two over the letters, two under them, three columns at each side. It is written
 * level first, in the canvas's top right corner, which the page leaves empty. */
#define RISE_X 180
#define RISE_H 19
static void cv_rise(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, uint16_t bg, int32_t rise)
{
    int32_t w = text_w(f, s) - 1, foot = f == &FONT_T ? 11 : 13, top = f == &FONT_T ? -8 : -10, under = 2, i, j;
    const char *q;
    for (q = s; *q; q++)
        if (*q == 'g' || *q == 'p' || *q == 'y')
            under = 5;                       /* the tail, and two rows */
    cv_rect(RISE_X, 0, 240 - RISE_X, RISE_H, bg);
    cv_text(RISE_X + 3, 2, f, s, c);
    for (i = -3; i < w + 3; i++)
        for (j = top; j <= under; j++) {
            uint16_t v = cv_px[(foot + j) * 240 + RISE_X + 3 + i];
            int32_t yy = y + j - ((i * rise + 8) >> 4), xx = x + i;
            if ((bg != C_BLACK || v != C_BLACK) && xx >= 0 && xx < 240 && yy >= 0 && yy < (int32_t)KNOB_H)
                cv_px[yy * 240 + xx] = v;
        }
    cv_rect(RISE_X, 0, 240 - RISE_X, RISE_H, C_BLACK);
}

#define KEY_W 21                             /* a white key, here */
static void draw_kinds(void)                 /* the groups, and the chosen one's kinds, as the keys lie: a mark a key, black
                                              * ones over white ones, its name rising from it. The chosen two last, over
                                              * their neighbours */
{
    static const uint8_t AT[GR_N] = {19, 44, 69, 105, 130};   /* over the gaps between the white ones, the outer ones of a
                                              * bunch a little further out: so they lie, and the names have more room */
    uint32_t g = pick.mode ? pick.group : ui.group, k, n = lg_group_n(g), last;
    for (last = 0; last < 2u; last++) {
        for (k = 0; k < GR_N; k++) {
            int32_t x = AT[k];
            uint16_t c = pick.mode == PICK_CHANGE && fits(k) != fits(g) ? C_DIM : RGB(176, 176, 184);
            if ((k == g) != last)
                continue;
            cv_rect(x - 5, 31, 10, 1, last ? C_HI : RGB(60, 60, 68));
            cv_rise(x, 27, &FONT_T, LG_GROUP_NAME[k], last ? C_BLACK : c, last ? C_HI : C_BLACK, 7);
        }
        for (k = 0; k < 11u; k++) {
            int32_t x = 3 + (int32_t)k * KEY_W;
            if ((pick.mode && k == pick.k) != last)
                continue;
            cv_rect(x, 62, KEY_W - 2, 1, last ? C_HI : k < n ? C_DIM : RGB(26, 26, 30));
            if (k < n)
                cv_rise(x + 2, 58, &FONT_XS, lg_def(g << 4 | k)->tag, last ? C_BLACK : C_AMB, last ? C_HI : C_BLACK, 10);
        }
    }
}

#define SLOT_ROW(i) ((int32_t)(i) * 25 / 2)   /* five rows in the panel's 63 */
static void draw_slots(void)                 /* a row a slot: what its output chain begins with; a mark at the one in use.
                                              * Under them NEW */
{
    uint32_t i, k;
    cv_rect(0, SLOT_ROW(sl.sel), 240, 13, sl.ask ? C_WHITE : C_HI);
    for (i = 0; i <= SEL_NEW; i++) {
        int32_t y = SLOT_ROW(i) - 1, x;
        int on = i == sl.sel;
        char t[2] = {(char)('1' + i), 0};
        if (i == SEL_NEW) {
            x = cv_text(9, y, &FONT_XS, "NEW", on ? C_BLACK : C_WHITE);
            cv_text(x + 8, y + 1, &FONT_T, "START OVER FROM THE FIRST CHAINS", on ? C_BLACK : C_GRAY);
            break;
        }
        if ((int32_t)i == sl.slot)
            cv_rect(2, y + 4, 3, 7, on ? C_BLACK : C_HI);
        cv_text(9, y, &FONT_XS, t, on ? C_BLACK : C_WHITE);
        x = 24;
        if (sl.s[i].copy > 1u) {
            cv_text(x, y, &FONT_XS, "empty", on ? C_BLACK : C_DIM);
            continue;
        }
        for (k = 0; k < SLOT_TAGS && sl.s[i].tags[k] != 0xFFu; k++) {
            const char *tag = lg_def(sl.s[i].tags[k])->tag;
            if (x + text_w(&FONT_XS, tag) > 222) {
                cv_text(x, y, &FONT_XS, "..", on ? C_BLACK : C_AMB);
                break;
            }
            x = cv_text(x, y, &FONT_XS, tag, on ? C_BLACK : LG_GROUP(sl.s[i].tags[k]) == GR_SOURCE ? C_WHITE : C_AMB) + 6;
        }
    }
}

static void draw_show(void)                  /* GLO's second page: what the screen shows besides, MASTER; a knob each */
{
    static const char *const NAME[LG_NP] = {"FPS", "LOAD", 0, "MASTER"};
    uint32_t i;
    cv_text(4, 0, &FONT_T, "ON THIS SCREEN ONLY", C_GRAY);
    cv_text(184, 0, &FONT_T, "BRIGHTNESS", C_GRAY);
    for (i = 0; i < LG_NP; i++) {
        int32_t x = (int32_t)i * 60 + 4;
        uint32_t is = show_level(i), most = SHOW_KNOB[i][1] ? 2u : 1u;
        if (!NAME[i])
            continue;
        cv_text(x, 13, &FONT_XS, NAME[i], C_GRAY);
        cv_text(x, 29, &FONT_S, !is ? "OFF" : most < 2u ? "ON" : is < 2u ? "SMALL" : "FULL", is ? C_WHITE : C_DIM);
        cv_rect(x, BARS_Y + 1, 52, 2, C_LINE);
        cv_rect(x, BARS_Y + 1, (int32_t)(52u * is / most), 2, C_HI);
    }
}

static void put_cents(char **p, uint32_t v)  /* 1.25 */
{
    put_uint(p, v / 100u);
    *(*p)++ = '.';
    put_uint(p, v / 10u % 10u);
    put_uint(p, v % 10u);
}

static uint32_t key_moves(uint32_t key, uint32_t at, char *t)   /* how many knobs and nodes free key 1..3 has, the ones of
                                              * the buffer sent out first; t (32): the at-th's name */
{
    uint32_t b, i, k, n = 0;
    for (b = 0; b < LG_BUFS; b++) {
        uint32_t c = b ? b - (b <= sent) : sent;
        for (i = 0; i < ch[c].n; i++) {
            const node_t *d = &nodes[ch[c].ix[i]];
            for (k = 0; k <= LG_NP; k++)
                if ((k < LG_NP ? knob_key(d, k) : d->oky) == key && n++ == at) {
                    char *p = t;
                    if (c != sent) {
                        put_str(&p, BUF_NAME[c]);
                        *p++ = ' ';
                    }
                    put_str(&p, lg_def(d->type)->tag);
                    *p++ = ' ';
                    put_str(&p, k < LG_NP ? lg_def(d->type)->p[k].name : "ON/OFF");
                    *p = 0;
                }
        }
    }
    return n;
}

#define FXK_W 14                             /* a black key's box: as wide, as high (STUTTER is 43); a row of text under them */
#define FXK_H 47
_Static_assert(FXK_W <= KNOB_H - FXK_H, "room under them to write a name in, before it is turned");
static void fx_key(uint32_t i, uint16_t bg, uint16_t c, int frame)   /* black key i's box, where the key is on the keyboard
                                              * (a white one: 15 wide), the effect's name in it, upwards */
{
    static const uint8_t AT[FX_N] = {1, 2, 3, 5, 6, 8, 9, 10, 12, 13, 15};   /* white keys to its left */
    int32_t x0 = AT[i] * 15 - FXK_W / 2, x, y;
    cv_rect(0, FXK_H, FXK_H, FXK_W, frame ? C_WHITE : bg);   /* lying, in the rows under them; then turned, to its place */
    if (frame)
        cv_rect(1, FXK_H + 1, FXK_H - 2, FXK_W - 2, bg);
    cv_text(3, FXK_H, &FONT_XS, FX[i].name, c);
    for (y = 0; y < FXK_W; y++)
        for (x = 0; x < FXK_H; x++)
            cv_px[(FXK_H - 1 - x) * 240 + x0 + y] = cv_px[(FXK_H + y) * 240 + x];
    cv_rect(0, FXK_H, FXK_H, FXK_W + 1, C_BLACK);
}

static void draw_fx(void)                    /* the effects as their black keys lie; under them the knobs of the one pressed
                                              * last, or what a free key moves */
{
    uint32_t i, g = fx.sel, n;
    char t[32], m[8], *p;
    int32_t x;
    for (i = 0; i < FX_N; i++) {
        int on = (fx.on >> i & 1u) != 0;
        uint32_t c = i < NKEY && !key_moves(i + 1u, 0, t) ? RGB(112, 112, 120) : RGB(196, 196, 204);   /* (one that moves
                                              * nothing yet) */
        fx_key(i, on ? C_HI : C_LINE, (uint16_t)(on ? C_BLACK : i == g ? C_WHITE : c), i == g && !on);
    }
    if (g < NKEY) {                          /* what it moves: as many as there is room for, and how many more */
        x = cv_text(4, FXK_H, &FONT_XS, FX[g].name, C_HI) + 10;
        n = key_moves(g + 1u, 0, t);
        if (!n) {
            x = cv_text(x, FXK_H + 1, &FONT_T, "NOTHING YET", C_WHITE);
            cv_hint(x + 10, FXK_H + 1, &FONT_T, "[ENV] GIVES IT A KNOB", C_GRAY);
        }
        for (i = 0; i < n; i++) {
            key_moves(g + 1u, i, t);
            p = m;
            *p++ = '+';
            put_uint(&p, n - i);
            *p = 0;
            if (x + text_w(&FONT_T, t) > (i + 1u < n ? 236 - 10 - text_w(&FONT_T, m) : 236)) {
                cv_text(x, FXK_H + 1, &FONT_T, m, C_GRAY);
                break;
            }
            x = cv_text(x, FXK_H + 1, &FONT_T, t, C_WHITE) + 10;
        }
        return;
    }
    cv_text(236 - text_w(&FONT_XS, FX[g].name), FXK_H, &FONT_XS, FX[g].name, C_HI);
    for (i = 0; i < FX_NK; i++) {
        uint32_t v = fx.v[g][i], lo = FX[g].k[i].lo, hi = FX[g].k[i].hi;
        if (!FX[g].k[i].name)
            continue;
        x = 4 + (int32_t)i * 60;
        p = t;
        put_str(&p, FX[g].k[i].before);
        if (FX[g].k[i].names) {
            put_str(&p, FX[g].k[i].names[v]);
        } else if (FX[g].k[i].cents) {
            put_cents(&p, v);
        } else {
            put_uint(&p, v);
        }
        put_str(&p, FX[g].k[i].after);
        *p = 0;
        cv_text(cv_text(x, FXK_H + 1, &FONT_T, FX[g].k[i].name, C_GRAY) + 4, FXK_H, &FONT_XS, t, C_WHITE);
        cv_rect(x, KNOB_H - 2, 52, 2, C_LINE);
        cv_rect(x, KNOB_H - 2, (int32_t)(52u * (v - lo) / (hi - lo)), 2, C_HI);
    }
}

/* the figures: a word, and a number that ends at x */
static void over_num(int32_t x, int32_t y, const char *name, int32_t at, uint32_t v, int tenths, const char *end)
{
    char t[12], *p = t;
    cv_text(x, y, &FONT_T, name, RGB(170, 170, 170));
    if (tenths)
        put_tenths(&p, v);
    else
        put_uint(&p, v);
    put_str(&p, end);
    *p = 0;
    cv_text(at - text_w(&FONT_T, t), y, &FONT_T, t, C_WHITE);
}

#define LOAD_W 50                            /* the small bar at 100 % */
#define LOAD_HOT 95u                         /* from here on it is red: with pictures lost the first core has 97 to 99 */
static void draw_over(void)                  /* into over_px */
{
    uint32_t i, fps = show_level(0), load = show_level(1), y = OVER_AT[OVER_LOW], c0, c1;
    over[OVER_TOP].w = (uint8_t)(fps > 1u ? 240u : fps ? 36u : 0u);
    over[OVER_TOP].h = 12;
    over[OVER_LOW].w = (uint8_t)(load > 1u ? 240u : load ? LOAD_W + 8u : 0u);
    over[OVER_LOW].h = load > 1u ? 24 : 10;
    if (!fps && !load)
        return;
    cv_begin(240, OVER_H, C_BLACK);
    if (fps > 1u) {
        cv_text(4, 0, &FONT_T, "FPS", RGB(170, 170, 170));
        over_num(66, 0, "PICTURE", 126, scr.pic10, 1, "");
        if (cam_on())
            over_num(148, 0, "CAMERA", 204, scr.usb10, 1, "");
        else
            cv_text(148, 0, &FONT_T, "CAMERA OFF", RGB(170, 170, 170));
    } else if (fps) {
        over_num(4, 0, "FPS", 33, (scr.pic10 + 5u) / 10u, 0, "");
    }
    c0 = scr.pc[LD_DRAW] + scr.pc[LD_JPEG] + scr.pc[LD_SCREEN];
    c1 = scr.two ? scr.pc1[0] + scr.pc1[1] : 0u;
    if (load > 1u) {                         /* (a total is the sum of what is after it, but for the waiting) */
        over_num(4, (int32_t)y, "CORE 1", 58, c0, 0, "%");
        over_num(66, (int32_t)y, "DRAW", 101, scr.pc[LD_DRAW], 0, "");
        over_num(108, (int32_t)y, "JPEG", 141, scr.pc[LD_JPEG], 0, "");
        over_num(148, (int32_t)y, "SCREEN", 193, scr.pc[LD_SCREEN], 0, "");
        over_num(200, (int32_t)y, "WAIT", 236, scr.pc[LD_WAIT], 0, "");
        y += 12u;
        if (scr.two) {
            over_num(4, (int32_t)y, "CORE 2", 58, c1, 0, "%");
            over_num(66, (int32_t)y, "DRAW", 101, scr.pc1[0], 0, "");
            over_num(108, (int32_t)y, "JPEG", 141, scr.pc1[1], 0, "");
        } else {
            cv_text(4, (int32_t)y, &FONT_T, "CORE 2 OFF", RGB(170, 170, 170));
        }
    } else if (load) {                       /* the busier core's */
        c0 = c1 > c0 ? c1 : c0;
        c0 = c0 > 100u ? 100u : c0;
        cv_rect(4, (int32_t)y + 3, LOAD_W, 4, RGB(85, 85, 85));
        cv_rect(4, (int32_t)y + 3, (int32_t)(LOAD_W * c0 / 100u), 4, c0 >= LOAD_HOT ? C_HOT : C_WHITE);
    }
    for (i = 0; i < 240u * OVER_H; i++) {
        uint32_t c = swap16(cv_px[i]), a = c >> 7 & 15u;
        a = c == C_HOT ? 1u : a > 3u ? a : 0u;
        over_px[i / 2u] = (uint8_t)(i & 1u ? over_px[i / 2u] | a << 4 : a);
    }
}

#define EASE_W 23
#define EASE_H 20
static void draw_ease(int32_t x, int32_t y, uint32_t e, uint32_t on)   /* how a step goes over to the next: from the one
                                              * below, at the left, to the one above, at the right (gray: no smooth, so
                                              * it does nothing) */
{
    int32_t i, v, was = EASE_H - 1;
    cv_rect(x, y + EASE_H + 2, EASE_W, 1, C_LINE);
    cv_rect(x, y - 2, EASE_W, 1, C_LINE);
    for (i = 0; i < EASE_W; i++) {
        v = EASE_H - 1 - (int32_t)(ease_at(e, (float)i * (1.0f / (float)(EASE_W - 1))) * (float)(EASE_H - 1) + 0.5f);
        cv_rect(x + i, y + v, 1, (was > v ? was - v : 1) + 1, on ? C_HI : C_GRAY);   /* (joined to the last) */
        was = v;
    }
}


#define FORM_W 23
#define FORM_H 13
static void draw_form(int32_t x, int32_t y, uint32_t form)   /* how an LFO goes, from the FROM below to the TO above: one
                                              * cycle and the first of the next; of those with a new value each, five */
{
    float step = form >= LF_RANDOM ? 5.0f / (float)FORM_W : 1.0f / (float)(FORM_W - 1);
    int32_t i, v, h, was = 0;
    for (i = 0; i < FORM_W; i++) {           /* two dots thick, joined to the last */
        v = FORM_H - 1 - (int32_t)((0.5f + 0.5f * lfo_wave(form, (float)i * step, 120u, BEATS)) * (float)(FORM_H - 1) + 0.5f);
        was = i ? was : v;                   /* (120: values well apart) */
        h = was < v ? v - was : was - v;
        cv_rect(x + i, y + (was < v ? was : v), h > 3 ? 2 : 1, h + 2, form ? C_LFO : C_GRAY);
        was = v;
    }
}

static void draw_seq(void)                   /* the target knob's list, its steps as bars. Under it what K1..K4 do now, each
                                              * in its column: with no key held how the list goes, and over it the names of
                                              * the knobs a held key turns; a step held, those and their values there. The
                                              * node's own list, after the knobs': high where it is on */
{
    static const char *const HOW[4] = {"fast", "smooth", "ease", "offset"};
    const node_t *n = node_at(ch[ed].focus);
    const lg_def_t *d = lg_def(n->type);
    uint32_t g = ui.target, own = ui.whole, i, keys = plat_keys(), held = NSTEP, many = 0, nk = nknobs(n->type);
    char t[32], *p = t;
    int32_t x;
    put_str(&p, "STEP");
    for (i = 0; i < NSTEP && !own; i++)
        if (keys >> WK[i] & 1u) {
            held = i;
            if (many++ < 6u) {
                *p++ = ' ';
                put_uint(&p, i + 1u);
            }
        }
    if (many > 6u)
        put_str(&p, " ..");
    *p = 0;
    if (held < NSTEP) {
        cv_text(4, 0, &FONT_XS, t, C_WHITE);
    } else {
        uint32_t from = own && nk == LG_NP, to = LG_GROUP(n->type) == GR_SOURCE ? nk : nk + 1u;
        for (i = from; i < to && i - from < LG_NP; i++) {   /* (four knobs and on/off: a place on, when it is there) */
            x = 4 + (int32_t)(i - from) * 60;
            cv_text(x, 0, &FONT_XS, i < nk ? d->p[i].name : "on/off", (own ? nk : g) == i ? C_HI : C_GRAY);
            if (i < nk ? n->len[i] : n->glen)   /* it has a list */
                cv_rect(x - 4, 6, 3, 3, C_SEQ);
        }
    }
    for (i = 0; i < NSTEP; i++) {
        int32_t h = i >= seq_len(n) ? 0 : 2 + (own ? 13 * (int32_t)(n->gate >> i & 1u) : bar_px(&d->p[g], (float)step_at(n, g, i), 13));
        x = 4 + (int32_t)i * 14 + (int32_t)(i / 4u) * 3;
        cv_rect(x, 31, 12, 1, C_LINE);
        if (h)
            cv_rect(x, 31 - h, 12, h, keys >> WK[i] & 1u ? C_WHITE : C_SEQ);
    }
    if (own)
        cv_hint(64, 40, &FONT_T, "[KEYS] 1 TO 16: ON, OFF", C_GRAY);
    for (i = 0; i < LG_NP; i++) {
        const lg_param_t *q = &d->p[i];
        uint32_t v = own ? n->goff : i == 1u ? n->smooth[g] : n->offset[g], c = C_WHITE;
        x = 4 + (int32_t)i * 60;
        p = t;
        if (held < NSTEP) {                  /* (gray: that knob has no such step yet, its own value) */
            if (q->kind == PK_NONE)
                continue;
            cv_text(x, 33, &FONT_XS, q->name, i == g ? C_HI : C_GRAY);
            put_value(&p, q, held < n->len[i] ? step_at(n, i, held) : n->p[i]);
            c = held < n->len[i] ? C_WHITE : C_GRAY;
        } else if (own && (i == 1u || i == 2u)) {   /* (on or off: nothing between) */
            continue;
        } else {
            cv_text(x, 33, &FONT_XS, HOW[i], C_GRAY);
            if (i == 0u) {
                put_str(&p, FAST_NAME[own ? n->gfast : n->fast[g]]);
            } else if (i == 2u) {
                put_str(&p, EASE_NAME[n->ease[g]]);
                draw_ease(x + 31, 37, n->ease[g], n->smooth[g]);
            } else {
                put_uint(&p, v / HUNDREDTH);
                *p++ = '.';
                put_uint(&p, v % 100u / 10u);
                put_uint(&p, v % 10u);
            }
        }
        *p = 0;
        cv_text(x, 47, &FONT_XS, t, c);
    }
}

static void put_far(char **p, const lg_param_t *q, int32_t far)   /* +0.40, -12 */
{
    *(*p)++ = far < 0 ? '-' : '+';
    if (q->kind == PK_ENUM)                  /* (its values have names, a distance not) */
        put_uint(p, (uint32_t)(far < 0 ? -far : far));
    else
        put_value(p, q, far < 0 ? -far : far);
}

static void draw_env(void)                   /* the target's free key, and where the key has it */
{
    const node_t *n = node_at(ch[ed].focus);
    const lg_param_t *q = &lg_def(n->type)->p[ui.target];
    uint32_t key = ui.whole ? n->oky : knob_key(n, ui.target);
    const char *more = LG_GROUP(n->type) != GR_SOURCE ? "[ALGORITHM] A KNOB, ON/OFF" : nknobs(n->type) > 1u ? "[ALGORITHM] ANOTHER KNOB" : "";
    char t[16], *p = t;
    int32_t x = cv_text(4, 0, &FONT_XS, ui.whole ? "on/off" : q->name, C_HI);
    if (ui.whole)
        put_str(&p, n->off ? "OFF" : "ON");
    else
        put_value(&p, q, n->p[ui.target]);
    *p = 0;
    x = cv_text(x + 5, 0, &FONT_XS, t, C_WHITE);
    if (x + 9 + hint_w(&FONT_T, more) < 240)
        cv_hint(x + 9, 1, &FONT_T, more, C_GRAY);
    knob_cell(0, "KEY", KEY_NAME[key]);
    if (key && ui.whole) {
        knob_cell(3, "TO", n->off ? "ON" : "OFF");
    } else if (key) {
        p = t;
        put_cents(&p, decay_of(n, ui.target));
        put_str(&p, " S");
        *p = 0;
        knob_cell(1, "DECAY", t);
        p = t;
        put_value(&p, q, knob_near(n, ui.target, n->to[ui.target]));
        *p = 0;
        knob_cell(3, "TO", t);
        p = t;
        put_far(&p, q, n->to[ui.target]);
        *p = 0;
        cv_text(236 - text_w(&FONT_T, t), 14, &FONT_T, t, C_GRAY);
    } else {
        cv_hint(64, 20, &FONT_T, "[OP1] [OP2] [OP3]: BLACK KEYS 1 TO 3.", C_GRAY);
        cv_hint(64, 33, &FONT_T, "PLAYED HERE, AND ON THE [FX] PAGE", C_GRAY);
    }
    draw_bars(BARS_Y);
}

static void draw_knobs(void)                 /* y 177..239: the node's knobs, or a page in their place */
{
    const node_t *n = node_at(ch[ed].focus);
    const lg_def_t *d = lg_def(n->type);
    char t[40], *p = t;
    uint32_t k, i, g = ui.target;
    cv_begin(240, KNOB_H, C_BLACK);
    if (ui.tempo) {
        put_tenths(&p, bpm10);
        *p = 0;
        cv_text(120 - text_w(&FONT_L, t) / 2, 6, &FONT_L, t, C_WHITE);
        cv_hint(4, 51, &FONT_T, ck.on ? "BPM, BY MIDI CLOCK      [PLAY] TAPPED: BEAT 1" : "BPM      [SELECT] BY 0.1      [ALGORITHM] BY 1", C_GRAY);
    } else if (ui.face == FACE_SLOTS) {
        draw_slots();
    } else if (ui.face == FACE_SHOW) {
        draw_show();
    } else if (ui.face == FACE_FX) {
        draw_fx();
    } else if (pick.mode || ui.face == FACE_KINDS || ui.gap) {
        draw_kinds();
    } else if (ui.face == FACE_SEQ) {
        draw_seq();
    } else if (ui.face == FACE_ENV) {
        draw_env();
    } else if (ui.face == FACE_LFO) {
        const lg_param_t *q = &d->p[g];
        int32_t x = cv_text(4, 0, &FONT_XS, q->name, C_HI);
        put_value(&p, q, n->p[g]);
        *p = 0;
        x = cv_text(x + 5, 0, &FONT_XS, t, C_WHITE);
        if (x + 9 + hint_w(&FONT_T, "[SEL] FROM AND TO TOGETHER") < 240)
            cv_hint(x + 9, 1, &FONT_T, "[SEL] FROM AND TO TOGETHER", C_GRAY);
        knob_cell(0, "FORM", FORM_NAME[n->lf[g]]);
        draw_form(34, 15, n->lf[g]);
        knob_cell(1, "RATE", RATE_NAME[n->lr[g]]);
        for (i = 0; i < 2u; i++) {
            p = t;
            put_value(&p, q, knob_near(n, g, n->le[i][g]));
            *p = 0;
            knob_cell(2u + i, i ? "TO" : "FROM", t);
        }
        draw_bars(BARS_Y);
    } else {
        if (plat_buttons() >> B_SEL & 1u && !(plat_buttons() >> B_EDIT & 1u)) {
            cv_hint(4, 0, &FONT_T, "[SEL] +   [SELECT] MOVE THE NODE", C_GRAY);
        } else if (!(plat_buttons() >> B_EDIT & 1u)) {   /* (with it the header says). Dark: not with this node (the
                                              * chain's source stays, a branch's is on or off with what takes it) */
            int32_t x = cv_hint(4, 0, &FONT_T, "[OCT+] ADD  ", C_GRAY);
            x = ch[ed].focus ? cv_hint(x, 0, &FONT_T, "[OCT-] CUT  [SEL] MOVE  ", C_GRAY)
                             : cv_text(x, 0, &FONT_T, "OCT- CUT  SEL MOVE  ", C_DIM);
            x = LG_GROUP(n->type) == GR_SOURCE ? cv_text(x, 0, &FONT_T, "ARP OFF  ", C_DIM)
                                               : cv_hint(x, 0, &FONT_T, n->off ? "[ARP] ON  " : "[ARP] OFF  ", C_GRAY);
            cv_hint(x, 0, &FONT_T, "[EDIT] UNDO", C_GRAY);
        }
        if (!nknobs(n->type)) {              /* o0..o3 */
            uint32_t b = n->type - ND_O0;
            if (b != ed)
                put_str(&p, "PICTURE OF ");
            put_str(&p, BUF_NAME[b]);
            put_str(&p, b == ed ? ", ONE FRAME AGO - NO KNOBS" : " - NO KNOBS");
            *p = 0;
            cv_text(4, 29, &FONT_XS, t, C_AMB);
        }
        for (k = 0; k < LG_NP; k++) {
            const lg_param_t *q = &d->p[k];
            int32_t x = (int32_t)k * 60 + 4;
            if (q->kind == PK_NONE)
                continue;
            p = t;
            put_value(&p, q, n->p[k]);
            *p = 0;
            knob_cell(k, q->name, t);
            {                                /* an LFO moves it; a key: after the name, a long one: by the value */
                const char *key = knob_key(n, k) ? KEY_NAME[knob_key(n, k)] : "";
                int32_t w = n->lf[k] ? text_w(&FONT_XS, "~") : 0, room = 53 - text_w(&FONT_XS, q->name) - w, y = 13;
                int big = text_w(&FONT_XS, key) <= room;
                x += 56 - room - w;
                if (text_w(&FONT_T, key) > room) {
                    x += room - text_w(&FONT_T, key) - 1;
                    y = 30;
                }
                if (w)
                    x = cv_text(x, y, &FONT_XS, "~", C_LFO);
                cv_text(x, big ? y : y + 1, big ? &FONT_XS : &FONT_T, key, C_ENV);
                x = (int32_t)k * 60 + 4;
            }
            if (n->len[k])                   /* a list: its steps in the bar's place (draw_bars) */
                cv_rect(x, 47, 52, 16, C_BLACK);
        }
        draw_bars(BARS_Y);
    }
    ui_blit(HEAD_H + CHAIN_H);
}

static void ui_draw(uint32_t part)
{
    if (part == UI_HEAD)
        draw_head();
    else if (part == UI_CHAIN)
        draw_chain();
    else if (part == UI_BARS) {
        cv_begin(240, 4, C_BLACK);
        draw_bars(0);
        ui_blit(HEAD_H + CHAIN_H + BARS_Y);
    }
    else if (part == UI_OVER)
        draw_over();
    else
        draw_knobs();
}

/* ------------------------------------------------------------------- video --- */
/* While a computer takes the camera: the frame just made as a JPEG into a free buffer of two (the other may still be
 * going out), the rows split between the cores; a frame the platform cannot take yet is held and offered again,
 * without encoding another. The quality: up to VQ_MAX, lower while the pictures are busy (a busy one at 75 can pass
 * the 32 KB a frame can be) */
#define VQ_MAX 75u
#define VQ_MIN 20u
static uint8_t vbuf[2][PLAT_VIDEO_MAX] PLAT_POOL __attribute__((aligned(4)));
static uint8_t enc_tmp[8192] PLAT_POOL;      /* the second core's row */
#define ENC_ROWS (enc_tmp + sizeof enc_tmp - LG_OUT_ROOM)   /* its rows with the effects on them, while there are any (a
                                              * JPEG row that then does not fit: the first core's, encode) */
static volatile int32_t enc_tmp_n;
static struct {
    int32_t held;
    uint32_t held_n;
    uint32_t encoded, over, lost;            /* lost: too big, in a row up to now */
    uint32_t q;                              /* the quality now */
} vid;

static void job_enc(uint32_t row)
{
    uint32_t t0 = plat_ticks24();
    enc_tmp_n = lg_jpeg_row(1, row, ENC_ROWS, enc_tmp, fx_cam.on ? sizeof enc_tmp - LG_OUT_ROOM : sizeof enc_tmp);
    c1_ticks[1] += plat_ticks24() - t0;
}

static int32_t rst(uint8_t *out, int32_t pos, uint32_t row)   /* RSTn after each row but the last */
{
    if (row + 1u < LG_JPEG_ROWS) {
        out[pos++] = 0xFF;
        out[pos++] = (uint8_t)(0xD0u + (row & 7u));
    }
    return pos;
}

static int32_t encode(uint8_t *out, uint32_t cap)   /* the buffer sent out -> bytes, -1 too big */
{
    int32_t pos = lg_jpeg_head(pict[cur[sent]], &fx_cam, vid.q, out, cap), n;
    uint32_t r, i;
    if (pos < 0)
        return -1;
    for (r = 0; r < LG_JPEG_ROWS; r += 2u) {  /* rows in pairs: r here, r + 1 on the second core */
        uint32_t pair = r + 1u < LG_JPEG_ROWS;
        int c1 = pair && plat_cpu2_on() && plat_cpu2_run(job_enc, r + 1u);
        n = cap - (uint32_t)pos > 4u ? lg_jpeg_row(0, r, OUT_TMP, out + pos, cap - (uint32_t)pos - 4u) : -1;
        if (n < 0) {
            if (c1)
                c1_wait();
            return -1;
        }
        pos = rst(out, pos + n, r);
        scr_feed();
        if (!pair)
            break;
        n = -1;
        if (c1) {
            if (c1_wait() == 0)
                n = enc_tmp_n;
            else
                cpu2_dropped++;
        }
        if (n >= 0 && (uint32_t)pos + (uint32_t)n + 4u <= cap) {
            for (i = 0; i < (uint32_t)n; i++)
                out[(uint32_t)pos + i] = enc_tmp[i];
        } else {                             /* (no second core, or its row would not fit: this core's) */
            n = cap - (uint32_t)pos > 4u ? lg_jpeg_row(0, r + 1u, OUT_TMP, out + pos, cap - (uint32_t)pos - 4u) : -1;
            if (n < 0)
                return -1;
        }
        pos = rst(out, pos + n, r + 1u);
        scr_feed();
    }
    out[pos++] = 0xFF;                       /* EOI */
    out[pos++] = 0xD9;
    return pos;
}

static void video_step(void)
{
    uint32_t i, k, t0;
    int32_t n;
    if (vid.held >= 0) {                     /* the last one first */
        if (!plat_video_send(vbuf[vid.held], vid.held_n))
            return;
        vid.held = -1;
    }
    for (i = 0; i < 2u && plat_video_busy(vbuf[i]); i++)
        ;
    if (i == 2u)
        return;                              /* both still going */
    t0 = plat_ticks24();
    k = ld_to(LD_JPEG);
    n = encode(vbuf[i], PLAT_VIDEO_MAX);
    ld_to(k);
    t0 = plat_ticks24() - t0;
    scr.c0_acc += t0;
    scr.enc += ((int32_t)(t0 / PLAT_TICKS_PER_US) - scr.enc) / 8;
    if (n <= 0) {                            /* too big: this frame lost, the next ones much lower */
        vid.over++;
        vid.lost++;
        vid.q = vid.q > VQ_MIN + 12u ? vid.q - 12u : VQ_MIN;
        return;
    }
    if (n > 26000 && vid.q > VQ_MIN)         /* towards 20..26 KB */
        vid.q -= n > 29000 && vid.q >= VQ_MIN + 6u ? 6u : 1u;
    else if ((uint32_t)n * 256u < 20000u * out_dim() && vid.q < VQ_MAX && !(fx.on & (1u << FX_BLACK | 1u << FX_STROBE)))
        vid.q++;                             /* (those make it small: without them it is what it was; MASTER does too: as
                                              * big as it would be with the light turned up at once, or more) */
    scr.bytes += (n - scr.bytes) / 8;
    vid.encoded++;
    vid.lost = 0;
    if (!plat_video_send(vbuf[i], (uint32_t)n)) {
        vid.held = (int32_t)i;
        vid.held_n = (uint32_t)n;
    }
}

/* --------------------------------------------------------------- the start --- */
/* LUMAGRAFT, moving (engine/logo.h): 1.6 s from when the platform is up, onto the first screen. Until then
 * the screen has its first frame, a line of light (app_splash). The letters show a chain of their own, as the first o0's:
 * a patch in a slot may be a dark one. The buffers' own pictures from LOGO_GO on.
 *
 * All 240 rows go, in bands: one is drawn, on both cores, while the last one is on the wire, in band_px and cv_px by
 * turns; the letters' next picture between them. It is timed by the clock: a slow frame is a frame fewer. The camera
 * waits for the end (its buffers hold the panel's picture and the letters'). Whatever is touched ends it, and does what
 * it always does */
#define IN_ROWS 40u
#define IN_BANDS (240u / IN_ROWS)
#define IN_BAND(b) ((b) & 1u ? cv_px : band_px)
#define IN_WORK (cv_px + 240u * IN_ROWS)
#define IN_BAND_T T_US(3520u)                /* on the wire */
#define IN_PANEL ((uint16_t *)(void *)vbuf)
#define IN_PANEL_N (240u * (240u - PIC_H))
#define IN_Y ((uint8_t *)vbuf + 2u * IN_PANEL_N)
#define IN_C enc_tmp
_Static_assert(IN_ROWS <= BAND && 480u * IN_ROWS + LOGO_WORK <= sizeof cv_px, "the start's bands");
_Static_assert(2u * IN_PANEL_N + LOGO_PIC * LOGO_PIC <= sizeof vbuf && LOGO_PIC * LOGO_PIC <= sizeof enc_tmp, "its pictures");
_Static_assert(PIC_H == LOGO_LIVE_H, "logo.h");

static logo_src_t intro_src(void)
{
    logo_src_t s;
    s.y = IN_Y;
    s.c = IN_C;
    s.live = pict[intro.shot];
    s.dim = master_dim();
    s.panel = IN_PANEL;
    s.work = IN_WORK;
    return s;
}

static void intro_start(void)
{
    static const struct { uint8_t type; int16_t p[2][2]; } CHAIN[3] = {   /* (chains_first's: knob, its value) */
        {ND_OSC, {{0, 200}, {2, 80}}}, {ND_NOISE, {{0, 29}, {0, 29}}}, {ND_MODULATE, {{0, 20}, {0, 20}}}};
    uint32_t i, k;
    for (i = 0; i < 3u; i++) {
        lg_node_t *n = &intro.node[i];
        const lg_def_t *d = lg_def(CHAIN[i].type);
        n->type = CHAIN[i].type;
        n->off = 0;
        for (k = 0; k < LG_NP; k++)
            n->v[k] = d->p[k].kind == PK_NONE ? 0.0f : lg_value(&d->p[k], (float)d->p[k].def);
        for (k = 0; k < 2u; k++)
            n->v[CHAIN[i].p[k][0]] = lg_value(&d->p[CHAIN[i].p[k][0]], (float)CHAIN[i].p[k][1]);
        n->ph[0] = n->ph[1] = 0.0f;
        for (k = 0; k < 11u; k++)            /* (it has bent by then) */
            lg_advance(n, 0.2f);
    }
    ui_copy = IN_PANEL;                      /* the panel, as the end shows it */
    ui_draw(UI_HEAD);
    ui_draw(UI_CHAIN);
    ui_draw(UI_KNOBS);
    ui_copy = 0;
    intro.next = intro.ready = intro.live = 0;
    intro.left = 0;
    intro.n = intro.work = intro.work_max = intro.gap_max = intro.met = 0;
    pan.rows = 240u;
    pan.w = T_US(21500u);
    pan.waits = 0;
    intro.on = 1;
}

static void intro_end(void)
{
    if (!intro.on)
        return;
    intro.on = 0;
    intro.left = 0;
    pan.rows = PIC_H;
    pan.w = T_US(13000u);
    pan.waits = 0;
    scr.left = 0;
    scr.fresh = intro.live;                  /* (none yet: soon) */
    scr.ui_dirty = UI_ALL | (scr.ui_dirty & UI_OVER);
}

static void intro_picture(float dt)          /* the letters' next picture, into pict[spare]: the frame before goes out
                                              * meanwhile (draw_rows) */
{
    const uint8_t *bufs[LG_BUFS];
    uint32_t i;
    for (i = 0; i < 3u; i++)
        lg_advance(&intro.node[i], dt);
    for (i = 0; i < LG_BUFS; i++)
        bufs[i] = pict[cur[i]];
    spare_free();
    lg_prepare(intro.node, 3, pict[spare], bufs, gray);
    draw_rows();
    intro.next = 1;
}

static void intro_take(void)                 /* its middle, to where the letters read it */
{
    uint32_t r, x;
    for (r = 0; r < LOGO_PIC; r++) {
        const uint8_t *p = pict[spare] + r * FB_W + LOGO_PIC_X, *q = p + FB_N;
        uint8_t *y = IN_Y + r * LOGO_PIC, *c = IN_C + r * LOGO_PIC;
        for (x = 0; x < LOGO_PIC; x++) {
            y[x] = p[x];
            c[x] = q[x];
        }
    }
    intro.next = 0;
}

#define IN_JOB 10u                           /* rows a round, half of them on the second core: 2 ms at most (JOB_US) */
_Static_assert(IN_ROWS % IN_JOB == 0, "whole rounds");
static void intro_rows(uint32_t y, uint32_t from, uint32_t part)
{
    logo_rows(y, IN_JOB, from, 2, IN_BAND(y / IN_ROWS) + y % IN_ROWS * 240u, part);
}
static void job_intro(uint32_t y)
{
    uint32_t t0 = plat_ticks24();
    intro_rows(y, 1, 1);
    c1_ticks[0] += plat_ticks24() - t0;
}

static void intro_band(void)                 /* the next band, every other row on the second core */
{
    uint32_t y, t0 = plat_ticks24(), was = ld_to(LD_SCREEN);
    for (y = intro.band * IN_ROWS; y < (intro.band + 1u) * IN_ROWS; y += IN_JOB) {
        int two = plat_cpu2_on() && plat_cpu2_run(job_intro, y);
        intro_rows(y, 0, 0);
        if (two && c1_wait() != 0) {
            cpu2_dropped++;
            two = 0;
        }
        if (!two)
            intro_rows(y, 1, 0);
    }
    ld_to(was);
    intro.work += (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
    intro.ready = 1;
}

static void intro_send(void)                 /* (the screen has taken the last one) */
{
    if (!intro.band)
        pan.t0 = pan_ticks();
    lcd_blit(0, intro.band * IN_ROWS, 240, IN_ROWS, IN_BAND(intro.band));
    sim_sent();
    intro.ready = 0;
    intro.band++;
    if (!--intro.left) {
        uint32_t w = pan_ticks() - pan.t0 + IN_BAND_T;
        pan.w = w > pan.w ? w : pan.w - (pan.w - w) / 16u;
        intro.met += pan.since >= 0 && !pan_clean(pan.since, w);
        intro.work_max = intro.work > intro.work_max ? intro.work : intro.work_max;
        intro.work = 0;
    }
}

static void intro_feed(void)                 /* as far as it goes without waiting */
{
    if (!intro.left)
        return;
    if (!intro.ready)
        intro_band();
    if (lcd_free() && (intro.band || !pan_wait()))
        intro_send();
}

static void intro_drain(void)                /* the rest of the frame, waiting for the screen */
{
    uint32_t was;
    while (intro.left) {
        if (!intro.ready)
            intro_band();
        was = ld_to(LD_WAIT);
        while (!lcd_idle())
            ;
        ld_to(was);
        intro_send();
    }
}

static void intro_pass(void)                 /* a pass of the main loop: a frame begun, the next picture drawn */
{
    uint32_t now;
    logo_src_t src;
    float t, dt;
    if (intro.left) {
        intro_feed();
        return;
    }
    if (!intro.n && !intro.next)
        intro_picture(0.0f);
    now = pan_ticks();
    if (!intro.n)
        intro.t0 = intro.at = now;
    else if (now - intro.at < T_US(28000u)) /* (30 a second: every other refresh) */
        return;
    t = (float)((now - intro.t0) / T_US(1u)) * 30e-6f;
    dt = (float)((now - intro.at) / T_US(1u)) * 2e-6f;
    if (t >= LOGO_END) {
        intro_end();
        return;
    }
    if (intro.next)
        intro_take();
    if ((now - intro.at) / T_US(1u) > intro.gap_max)
        intro.gap_max = (now - intro.at) / T_US(1u);
    intro.at = now;
    intro.n++;
    intro.shot = cur[ed];
    src = intro_src();
    logo_frame(t, &src);
    intro.band = 0;
    intro.left = IN_BANDS;
    intro_feed();
    if (t < LOGO_GO) {
        if (intro.n & 1u)                    /* (every other frame: it moves slowly, and leaves time for the outlines) */
            intro_picture(dt);
    } else {
        make_frame();
        pics++;
        intro.live = 1;
    }
}

/* ------------------------------------------------------------------ second --- */
static uint32_t percent(uint32_t ticks, uint32_t us)   /* of so long, to the nearest */
{
    uint32_t v = (ticks / PLAT_TICKS_PER_US + us / 200u) / (us / 100u);
    return v > 100u ? 100u : v;
}

static void scr_second(void)                 /* once a second: the rates, the load; a line to the console */
{
    uint32_t now = plat_ticks24(), us, f, i;
    char t[448], *p = t;
    if (now - scr.t_sec < 1000000u * PLAT_TICKS_PER_US)
        return;
    us = (now - scr.t_sec) / PLAT_TICKS_PER_US;
    f = plat_video_frames();
    ld_to(ld.in);                            /* (up to now) */
#ifdef PLAT_HOST
    if (!sim.figures)
#endif
    {
        scr.usb10 = (f - scr.f_sec) * 100000u / (us / 100u);
        scr.pic10 = (pics - scr.p_sec) * 100000u / (us / 100u);
        scr.c0 = percent(scr.c0_acc, us);
        for (i = 0; i < LD_N; i++)
            scr.pc[i] = percent(ld.sum[i], us);
        for (i = 0; i < 2u; i++)
            scr.pc1[i] = percent(c1_ticks[i] - scr.c1_sec[i], us);
        scr.two = (uint32_t)plat_cpu2_on();
    }
    scr.t_sec = now;
    scr.f_sec = f;
    scr.p_sec = pics;
    for (i = 0; i < 2u; i++)
        scr.c1_sec[i] = c1_ticks[i];
    for (i = 0; i < LD_N; i++)
        ld.sum[i] = 0;
    scr.c0_acc = 0;
    if (show.on & ~(uint32_t)SHOW_MASTER)
        scr.ui_dirty |= UI_OVER;
#ifndef PLAT_HOST
    if (!plat_console_open())
        return;
    if (!intro.told && !intro.on && intro.n) {   /* the start's frames: how many, the longest gap; drawing one */
        put_str(&p, "START ");
        put_uint(&p, intro.n);
        put_str(&p, " frames, apart at most ");
        put_uint(&p, intro.gap_max);
        put_str(&p, " us, drawn in at most ");
        put_uint(&p, intro.work_max);
        put_str(&p, " us, a refresh met ");
        put_uint(&p, intro.met);
        *p = 0;
        out_line(t);
        p = t;
        intro.told = 1;
    }
    put_str(&p, "PIC ");
    put_tenths(&p, scr.pic10);
    put_str(&p, " USB ");
    put_tenths(&p, scr.usb10);
    put_str(&p, " fps  draw ");
    put_uint(&p, (uint32_t)scr.rnd);
    put_str(&p, " us  jpeg ");
    put_uint(&p, (uint32_t)scr.enc);
    put_str(&p, " us ");
    put_uint(&p, (uint32_t)scr.bytes);
    put_str(&p, " B q");
    put_uint(&p, vid.q);
    put_str(&p, "  load ");
    put_uint(&p, scr.c0);
    *p++ = '/';
    put_uint(&p, scr.pc1[0] + scr.pc1[1]);
    put_str(&p, "%  1: draw ");              /* what is in them (the figures over the picture) */
    put_uint(&p, scr.pc[LD_DRAW]);
    put_str(&p, " jpeg ");
    put_uint(&p, scr.pc[LD_JPEG]);
    put_str(&p, " screen ");
    put_uint(&p, scr.pc[LD_SCREEN]);
    put_str(&p, " wait ");
    put_uint(&p, scr.pc[LD_WAIT]);
    put_str(&p, "  2: draw ");
    put_uint(&p, scr.pc1[0]);
    put_str(&p, " jpeg ");
    put_uint(&p, scr.pc1[1]);
    put_str(&p, "  over ");
    put_uint(&p, vid.over);
    put_str(&p, " dropped ");
    put_uint(&p, cpu2_dropped);
    put_str(&p, " bad ");
    put_uint(&p, lg_fails);
    put_str(&p, " screen ");                 /* its pictures: no refresh met / all, first to last row (us) */
    put_uint(&p, pan.clean);
    *p++ = '/';
    put_uint(&p, pan.n);
    *p++ = ' ';
    put_uint(&p, pan.n ? pan.w_sum / pan.n : 0u);
    *p++ = '.';
    *p++ = '.';
    put_uint(&p, pan.w_max / PLAT_TICKS_PER_US);
    put_str(&p, " late ");
    put_uint(&p, pan.late);
    put_str(&p, " refresh ");
    put_uint(&p, pan.full_t / PLAT_TICKS_PER_US);
    pan.n = pan.clean = pan.late = pan.w_max = pan.w_sum = 0;
    put_str(&p, " bufs ");
    for (i = 0; i < LG_BUFS; i++)
        if (bufs_used() >> i & 1u)
            *p++ = (char)('0' + i);
    *p++ = ' ';
    for (i = 0; i < ch[sent].n && p < t + sizeof t - 12; i++) {
        *p++ = nodes[ch[sent].ix[i]].off ? '-' : ' ';
        put_str(&p, lg_def(nodes[ch[sent].ix[i]].type)->tag);
    }
    *p = 0;
    out_line(t);
    if (ck.on) {                             /* the MIDI clock: its count, its tempo in 1/1000 BPM; the beat by it, and ours,
                                              * in 1/1000; the longest the flash's writing held it up */
        p = t;
        put_str(&p, "CLOCK ");
        put_uint(&p, ck.pos);
        put_str(&p, " at ");
        put_uint(&p, (uint32_t)(CK_GAP(0.01f) / ck.per + 0.5f));
        put_str(&p, " beat ");
        put_uint(&p, (uint32_t)(int32_t)(beat_wrap(ck_beat(ck_now())) * 1000.0f));
        put_str(&p, " ours ");
        put_uint(&p, (uint32_t)(int32_t)(beat_now() * 1000.0f));
        put_str(&p, " held ");
        put_uint(&p, ck.held);
        ck.held = 0;
        *p = 0;
        out_line(t);
    }
#else
    (void)i, (void)p, (void)t;
#endif
}

/* ------------------------------------------------------------------- bench --- */
/* What each node costs: the whole picture on one core (us), with its knobs where it starts. A geometry or modulate node
 * after a repeat (so that its coordinates are a register's) less the same without it; a color node on a gradient, a
 * blend of two oscs. From the console ('b') or the host's `bench`; the picture stutters for some seconds */
static uint32_t bench_one(const uint8_t *kinds, uint32_t n)
{
    const uint8_t *bufs[LG_BUFS];
    uint32_t i, k, t0;
    for (i = 0; i < LG_BUFS; i++)
        bufs[i] = pict[cur[i]];
    for (i = 0; i < n; i++) {
        const lg_def_t *d = lg_def(kinds[i]);
        plan[i].type = kinds[i];
        plan[i].off = 0;
        for (k = 0; k < LG_NP; k++)
            plan[i].v[k] = d->p[k].kind == PK_NONE ? 0.0f : lg_value(&d->p[k], (float)d->p[k].def);
        plan[i].ph[0] = plan[i].ph[1] = 0.1f;
    }
    spare_free();
    t0 = plat_ticks24();
    for (i = 0; i < 2u; i++) {
        lg_prepare(plan, n, pict[spare], bufs, 0);
        lg_rows(0, FB_H, 0, 1);
    }
    return (plat_ticks24() - t0) / PLAT_TICKS_PER_US / 2u;
}

static uint32_t bench_at = GR_N << 4;         /* the next kind to time; past the last: not at it */
static void bench_step(void)                 /* one kind a pass of the main loop (the watchdog is fed there) */
{
    char t[64], *p = t;
    uint8_t c[3] = {ND_OSC, ND_REPEAT, (uint8_t)bench_at};
    uint32_t us, bare = 0, type = bench_at, g = LG_GROUP(type);
    if (g >= GR_N)
        return;
    if (g == GR_SOURCE) {                    /* (a buffer read as it is would only be a copy) */
        c[0] = (uint8_t)type;
        us = bench_one(c, 2);
    } else if (g == GR_GEOMETRY) {           /* (before the repeat in the chain: after it for the coordinates) */
        c[1] = (uint8_t)type;
        c[2] = ND_REPEAT;
        us = bench_one(c, 3);
        c[1] = ND_REPEAT;
        bare = bench_one(c, 2);
    } else if (g == GR_COLOR) {
        c[0] = ND_GRADIENT;
        us = bench_one(c, 3);
        bare = bench_one(c, 2);
    } else {                                 /* (its branch, an osc, in it) */
        c[1] = ND_OSC;
        us = bench_one(c, 3);
        bare = bench_one(c, 1);
    }
    put_str(&p, "BENCH ");
    put_str(&p, lg_def(type)->name);
    *p++ = ' ';
    put_uint(&p, us > bare ? us - bare : 0u);
    put_str(&p, " us, one core");
    *p = 0;
    out_line(t);
    bench_at = (type & 15u) + 1u < lg_group_n(g) ? type + 1u : (g + 1u) << 4;
}

/* ------------------------------------------------------------------- input --- */
/* A knob's pace, 0..4, by the time between its clicks (Walzwerk's): slow, 0, a unit a click, so a value is met exactly;
 * faster, more of them (turned). A turn begun (after a quarter second's rest) or turned back starts slow; a pace that
 * slows is taken at once, one that quickens halfway */
static struct {
    uint32_t at;                             /* the last click */
    float ms;                                /* the time between clicks */
    int32_t dir;
} pace_st[4];

static int32_t knob_pace(uint32_t k, int32_t d)
{
    uint32_t now = plat_ms(), gap = now - pace_st[k].at;
    int32_t dir = d < 0 ? -1 : 1;
    float each = (float)gap / (float)(d < 0 ? -d : d), ms = pace_st[k].ms;
    if (dir != pace_st[k].dir || gap > 250u)
        ms = 100.0f;
    else
        ms = each >= ms ? each : 0.5f * (ms + each);
    pace_st[k].at = now;
    pace_st[k].ms = ms;
    pace_st[k].dir = dir;
#ifdef PLAT_HOST
    if (plat_host_exact)                     /* (a script's `spin`: as many units as it says) */
        return 0;
#endif
    return ms > 50.0f ? 0 : ms > 33.0f ? 1 : ms > 20.0f ? 2 : ms > 12.5f ? 3 : 4;
}

static const uint8_t PACE[2][5] = {{1, 2, 4, 8, 16}, {1, 3, 8, 24, 60}};   /* units a click; the second: knobs of more
                                              * than 700, so that they too are crossed in a turn or two */
static int16_t turned(const lg_param_t *q, int32_t u, int32_t d, int32_t pace)   /* a value d clicks on */
{
    int32_t v, mid = q->kind == PK_OCT ? q->per : 0;
    v = u + d * (q->kind >= PK_INT ? 1 : PACE[q->hi - q->lo > 700][pace]);
    if (q->kind >= PK_BIP && q->kind <= PK_OCT && ((u < mid && v > mid) || (u > mid && v < mid)))
        v = mid;                             /* (spun past the middle: at it first) */
    return (int16_t)clamp(v, q->lo, q->hi);
}

static void list_long(node_t *n, uint32_t k, uint32_t len)   /* (the focus's node) at least len steps: the new ones where
                                              * the knob is */
{
    if (n->len[k] < len)
        undo_mark(ST_MORE, k, n->len[k], 0);
    while (n->len[k] < len && n->len[k] < NSTEP)
        n->step[k][n->len[k]++] = 0;
}

static int16_t lfo_reach(const lg_param_t *q, int32_t u)   /* how far to both sides an LFO goes at first: half the value (a
                                              * fifth of the knob, where the steps are even), rounded down */
{
    static const int16_t ROUND[] = {5000, 2000, 1000, 500, 200, 100, 50, 20, 10, 5, 2, 1};
    int32_t w = q->kind == PK_LIN || q->kind == PK_BIP ? q->hi / 5 : q->kind >= PK_INT ? (q->hi - q->lo) / 5 : (u < 0 ? -u : u) / 2;
    uint32_t i = 0;
    if (!w)                                  /* (a speed at 0) */
        w = q->hi / 20;
    while (i < sizeof ROUND / sizeof ROUND[0] - 1u && ROUND[i] > w)
        i++;
    return ROUND[i];
}

static void lfo_turn(node_t *n, uint32_t k, int32_t d, int32_t pace, int both)   /* the LFO page's knobs, about ui.target */
{
    uint32_t g = ui.target;
    const lg_param_t *q = &lg_def(n->type)->p[g];
    if (k == 0u) {
        uint32_t to = (uint32_t)clamp((int32_t)n->lf[g] + d, 0, (int32_t)LF_N - 1);
        if (!to != !n->lf[g])                /* put there, or away: as with a button */
            undo_mark(ST_LFO, g, n->lf[g], 0);
        if (!n->lf[g] && d > 0 && !ends_set(n, g)) {
            n->le[1][g] = lfo_reach(q, n->p[g]);
            n->le[0][g] = (int16_t)-n->le[1][g];
            ends_are_set(n, g);
        }
        n->lf[g] = (uint8_t)to;
        scr.ui_dirty |= UI_CHAIN;
    } else if (k == 1u) {
        n->lr[g] = RATE_ORDER[clamp((int32_t)order_at(RATE_ORDER, n->lr[g]) + d, 0, (int32_t)NRATE - 1)];
    } else {                                 /* FROM, TO: from the value shown */
        int32_t v = n->p[g], u, w;
        k -= 2u;
        u = knob_near(n, g, n->le[k][g]);
        w = knob_near(n, g, n->le[k ^ 1u][g]);
        if (both && (((u <= q->lo || u >= q->hi) && (w < v ? v - w : w - v) > (u < v ? v - u : u - v))
                     || (u + w == 2 * v && turned(q, u, d, pace) == u && turned(q, w, -d, pace) != w))) {
            k ^= 1u;                         /* (this one stopped at the knob's end, nearer than the other, or as near and
                                              * turned on that way: by the other, which would jump as near, or not move) */
            d = -d;
            u = w;
        }
        n->le[k][g] = (int16_t)(turned(q, u, d, pace) - n->p[g]);
        if (both)
            n->le[k ^ 1u][g] = (int16_t)-n->le[k][g];
        if (n->le[0][g] || n->le[1][g])
            ends_are_set(n, g);
    }
    scr.ui_dirty |= UI_KNOBS;
}

static void env_set(uint32_t key)            /* the ENV page's target has that key now; 0: none */
{
    node_t *n = node_at(ch[ed].focus);
    uint32_t g = ui.target;
    if (key == (ui.whole ? n->oky : knob_key(n, g)))
        return;                              /* (played, not changed) */
    undo_mark(ST_KEY, ui.whole ? LG_NP : g, ui.whole ? n->oky | (uint32_t)n->off << 2 : knob_key(n, g), 0);
    if (ui.whole) {
        if (key && !n->oky)
            n->off = 1;                      /* (on only while it is held) */
        else if (!key && n->oky)
            n->off = 0;
        n->oky = (uint8_t)key;
    } else {
        const lg_param_t *q = &lg_def(n->type)->p[g];
        if (key && !knob_key(n, g) && !n->to[g]) {   /* well away from where it is */
            int32_t by = 2 * lfo_reach(q, n->p[g]);
            n->to[g] = (int16_t)(knob_near(n, g, n->p[g] + by <= q->hi ? by : -by) - n->p[g]);
        }
        n->ky = (uint8_t)((n->ky & ~(3u << (2u * g))) | key << (2u * g));
    }
    scr.ui_dirty |= UI_ALL;
}

static void env_turn(node_t *n, uint32_t k, int32_t d, int32_t pace)   /* the ENV page's knobs */
{
    uint32_t g = ui.target, key = ui.whole ? n->oky : knob_key(n, g);
    if (!k) {
        env_set((uint32_t)clamp((int32_t)key + d, 0, (int32_t)NKEY));
    } else if (k == 1u && key && !ui.whole) {
        decay_set(n, g, (uint32_t)clamp((int32_t)decay_of(n, g) + d * PACE[0][pace], 0, (int32_t)DECAY_MAX));
        scr.ui_dirty |= UI_KNOBS;
    } else if (k == 3u && key) {
        if (ui.whole)
            n->off = d > 0;                  /* (TO: the other way) */
        else                                 /* from the value shown */
            n->to[g] = (int16_t)(turned(&lg_def(n->type)->p[g], knob_near(n, g, n->to[g]), d, pace) - n->p[g]);
        scr.ui_dirty |= ui.whole ? UI_ALL : UI_KNOBS;
    }
}

static void knob_turn(uint32_t k, int32_t d, uint32_t keys, int sel)   /* sel: SEL held */
{
    node_t *n = node_at(ch[ed].focus);
    const lg_param_t *q = &lg_def(n->type)->p[k];
    uint32_t g = ui.target, i, steps = 0;
    int32_t pace = knob_pace(k, d);
    if (ui.face == FACE_FX && k < FX_NK && FX[fx.sel].k[k].name) {
        uint16_t *v = &fx.v[fx.sel][k];
        i = FX[fx.sel].k[k].hi;
        *v = (uint16_t)clamp(*v + d * (i >= 100u ? PACE[0][pace] : 1), FX[fx.sel].k[k].lo, (int32_t)i);
        scr.ui_dirty |= UI_KNOBS;
    }
    if (ui.face == FACE_SHOW && SHOW_KNOB[k][0]) {   /* a step a click: off, small, in full; MASTER off, on */
        const uint8_t *s = SHOW_KNOB[k];
        int32_t v = clamp((int32_t)show_level(k) + d, 0, s[1] ? 2 : 1);
        uint8_t on = (uint8_t)((show.on & ~((uint32_t)s[0] | s[1])) | (v ? s[v - 1] : 0u));
        if (on != show.on) {
            show.on = on;
            show.keep = 1;
            scr.ui_dirty |= UI_KNOBS | UI_OVER;
        }
    }
    if (pick.mode || ui.gap || AWAY(ui.face))   /* (no knobs on the panel) */
        return;
    if (ui.face == FACE_KINDS) {
        ui.face = FACE_KNOBS;
        scr.ui_dirty |= UI_ALL;              /* (a knob that is none here closes the list too) */
    }
    if (ui.face == FACE_LFO) {
        lfo_turn(n, k, d, pace, sel);
        return;
    }
    if (ui.face == FACE_ENV) {
        env_turn(n, k, d, pace);
        return;
    }
    if (ui.face == FACE_SEQ) {
        uint8_t *fast = ui.whole ? &n->gfast : &n->fast[g], *offset = ui.whole ? &n->goff : &n->offset[g];
        for (i = 0; i < NSTEP && !ui.whole; i++)
            steps |= (keys >> WK[i] & 1u) << i;
        if (ui.whole && (k == 1u || k == 2u))
            return;                          /* (on or off: nothing between) */
        if (!steps) {
            if (k == 0u) {
                *fast = FAST_ORDER[clamp((int32_t)order_at(FAST_ORDER, *fast) + d, 0, (int32_t)NFAST - 1)];
            } else if (k == 1u) {
                n->smooth[g] = (uint8_t)clamp((int32_t)n->smooth[g] + d * PACE[0][pace], 0, (int32_t)HUNDREDTH);
            } else if (k == 2u) {
                n->ease[g] = (uint8_t)clamp((int32_t)n->ease[g] + d, 0, (int32_t)EA_N - 1);
                if (!n->smooth[g])           /* (an ease is nothing without it; hydra's does the same) */
                    n->smooth[g] = HUNDREDTH;
            } else {
                *offset = (uint8_t)clamp((int32_t)*offset + d * PACE[0][pace], 0, (int32_t)HUNDREDTH - 1);
            }
            scr.ui_dirty |= UI_KNOBS;
            return;
        }
        if (q->kind == PK_NONE)
            return;
        step_tap = 0;
        ui.target = (uint8_t)k;
        ui.whole = 0;
        for (i = NSTEP; !(steps >> (i - 1u) & 1u); i--)
            ;
        list_long(n, k, i);                  /* (one change, to the last of those held) */
        for (i = 0; i < NSTEP; i++)
            if (steps >> i & 1u)
                n->step[k][i] = (int16_t)(turned(q, step_at(n, k, i), d, pace) - n->p[k]);
        scr.ui_dirty |= UI_KNOBS | UI_CHAIN;
        return;
    }
    if (q->kind == PK_NONE)
        return;
    n->p[k] = turned(q, n->p[k], d, pace);
    ui.target = (uint8_t)k;
    ui.whole = 0;
    scr.ui_dirty |= UI_KNOBS;
}

static void knob_in(uint32_t k, int32_t d, uint32_t keys, int sel)   /* that, and a change to the patch only if something is
                                              * another value now (a knob at its end is none) */
{
    const uint8_t *n = (const uint8_t *)node_at(ch[ed].focus);
    uint8_t was[sizeof(node_t)];             /* (nothing in it but its members: 228 bytes) */
    uint32_t i;
    for (i = 0; i < sizeof was; i++)
        was[i] = n[i];
    knob_turn(k, d, keys, sel);
    for (i = 0; i < sizeof was && was[i] == n[i]; i++)
        ;
    if (i < sizeof was)
        touched();
}

static void black_key(uint32_t group)
{
    if (pick.mode == PICK_CHANGE && fits(group) != fits(pick.group)) {
        say("ANOTHER KIND OF NODE");
        return;
    }
    if (pick.mode) {
        if (pick.group != group)
            pick.k = ui.last[group];
        pick.group = group;
    } else if (!ui.gap) {                    /* (the same key again: away with the list) */
        ui.face = ui.face == FACE_KINDS && ui.group == group ? FACE_KNOBS : FACE_KINDS;
    }
    ui.group = group;
    scr.ui_dirty |= UI_ALL;
}

static void gate_key(uint32_t k)             /* the node's own list, its step k: on, or off; one past its end: on, and those
                                              * up to it off */
{
    node_t *n = node_at(ch[ed].focus);
    if (k < n->glen) {
        n->gate ^= (uint16_t)(1u << k);      /* (as a step's value: not one of undo's steps) */
        touched();
    } else {
        undo_mark(ST_MORE, LG_NP, n->glen, 0);
        n->gate = (uint16_t)((n->gate & ((1u << n->glen) - 1u)) | 1u << k);
        n->glen = (uint8_t)(k + 1u);
    }
    scr.ui_dirty |= UI_KNOBS | UI_CHAIN;
}

static void white_key(uint32_t k)
{
    uint32_t g = pick.mode ? pick.group : ui.group;
    if (ui.face == FACE_SEQ && !pick.mode && ui.whole) {
        gate_key(k);
        return;
    }
    if (ui.face == FACE_SEQ && !pick.mode) { /* a step: held, a knob turns it; only tapped, the list goes to it */
        step_tap |= 1u << k;
        return;
    }
    if (k >= lg_group_n(g))
        return;
    if (pick.mode) {
        pick.k = k;
        pick_take();
        return;
    }
    ui.face = FACE_KNOBS;
    oct.on = 0;
    add(g << 4 | k);
    focus_new();
}

static void lights(void)
{
    const node_t *n = node_at(ch[ed].focus);
    uint32_t b = 0, k, keys = 0, dim = 0, g = pick.mode ? pick.group : ui.group, at;
    float f = beat - (float)(int32_t)beat;
    if (ui.face == FACE_LFO)
        b |= 1u << B_LFO;
    if (ui.face == FACE_SEQ)
        b |= 1u << B_SEQ;
    if (ui.face == FACE_SLOTS)
        b |= 1u << B_GLO | 1u << B_SAVE | (uint32_t)(sl.ask != 0u) << B_OCTDN;
    if (ui.face == FACE_SHOW)
        b |= 1u << B_GLO;
    if (ui.face == FACE_FX)
        b |= 1u << B_FX;
    if (ui.face == FACE_ENV)
        b |= 1u << B_ENV;
    if (!AWAY(ui.face) && !ui.gap && node_off(n))
        b |= 1u << B_ARP;
    if (pick.mode || ui.gap == GAP_OPEN)
        b |= 1u << B_OCTUP;
    b |= plat_buttons() & (1u << B_SEL | 1u << B_EDIT);
    if (ed == sent)
        b |= 1u << B_REC;
    if (f < 0.12f)
        b |= 1u << B_PLAY;
    for (k = 0; k < GR_N && !AWAY(ui.face) && ui.face != FACE_ENV; k++)
        dim |= 1u << BK[k];
    if (ui.face == FACE_SLOTS) {             /* the slots in use, the one chosen */
        for (k = 0; k < NSLOT; k++)
            dim |= (uint32_t)(sl.s[k].copy < 2u) << WK[k];
        dim |= 1u << WK[SEL_NEW];
        keys |= 1u << WK[sl.sel];
    } else if (ui.face == FACE_FX) {
        for (k = 0; k < FX_N; k++) {
            dim |= 1u << BK[k];
            keys |= (fx.on >> k & 1u) << BK[k];
        }
    } else if (ui.face == FACE_ENV) {        /* the free keys: the target's, those held */
        uint32_t key = ui.whole ? n->oky : knob_key(n, ui.target);
        for (k = 0; k < NKEY; k++) {
            dim |= 1u << BK[k];
            keys |= (k + 1u == key || fx.on >> k & 1u ? 1u : 0u) << BK[k];
        }
    } else if (ui.face == FACE_SEQ && !pick.mode) { /* the list, the step it is at */
        for (k = 0; k < seq_len(n); k++)     /* (the node's own: where it is on) */
            dim |= (ui.whole ? n->gate >> k & 1u : 1u) << WK[k];
        if (seq_len(n)) {
            fx_round();                      /* (the beat may have been set anew since the last picture) */
            time_of(bufs_read(1u << sent) >> ed & 1u);
            at = ui.whole ? gate_at(n) : step_now(n->len[ui.target], n->fast[ui.target], n->offset[ui.target]);
            time_of(0);
            keys |= 1u << WK[at];
        }
    } else if (ui.face != FACE_SHOW) {       /* (no key does anything there) */
        keys |= 1u << BK[g];
        for (k = 0; k < lg_group_n(g); k++)
            dim |= 1u << WK[k];
        if (pick.mode)
            keys |= 1u << WK[pick.k];
        else if (LG_GROUP(n->type) == g && !ui.gap)
            keys |= 1u << WK[n->type & 15u];
    }
#ifdef PLAT_HOST
    sim.keylights = keys | dim;
    sim.keylit = keys;
#endif
    plat_lights(b, keys, 1u << B_OCTUP | 1u << B_OCTDN | 1u << B_FX | 1u << B_ENV | 1u << B_EDIT | 1u << B_LFO | 1u << B_HOME | 1u << B_PLAY
                         | 1u << B_SEL | 1u << B_SEQ | 1u << B_REC | 1u << B_GLO | 1u << B_SAVE | 1u << B_ARP,
                dim, 1);
}

static void sel_move(int32_t d)
{
    int32_t s = d > 0 ? 1 : -1;
    pick_end();
    if (ui.gap) {
        say("NO NODE HERE");
        return;
    }
    for (; d; d -= s)
        if (!chain_move(s)) {
            if (!ch[ed].focus)
                say("THE SOURCE STAYS");
            break;
        }
    focus_new();
}

static struct { uint8_t used; } tempo;       /* this hold of PLAY turned the tempo: no tap */

static void input(void)
{
    uint32_t down, kdown, up, tap_ms, k, held, keys, edit = 0, lk = plat_lock();
    int32_t e, sel, algo;
    down = edge.btn_down;
    kdown = edge.key_down;
    up = edge.play_up;
    tap_ms = edge.tap_ms;
    held = edge.btn_held | plat_buttons();
    keys = edge.key_held | plat_keys();
    edge.btn_down = edge.key_down = edge.btn_held = edge.key_held = 0;
    edge.play_up = 0;
    plat_unlock(lk);
    sel = plat_enc(EN_SELECT);
    algo = plat_enc(EN_ALGO);
    if (down || kdown || sel || algo)
        intro_end();                         /* (and what it does) */
    if (held >> B_EDIT & 1u) {               /* EDIT held: they undo and redo, and nothing else on any page */
        edit = down & (1u << B_OCTUP | 1u << B_OCTDN);
        down &= ~edit;
    }
    if (flip.on && !(held >> B_ARP & 1u)) {  /* let go, on whatever page */
        node_t *n = &nodes[flip.at];
        uint32_t b, there = 0;
        for (b = 0; b < LG_BUFS; b++)        /* (not taken out meanwhile: undo brings it back as it was) */
            for (k = 0; k < ch[b].n; k++)
                there |= ch[b].ix[k] == flip.at;
        if (there && flipped(n) && plat_ms() - flip.ms < FLIP_MS) {
            n->off ^= 1u;                    /* (played like a knob: not one of undo's steps) */
            touched();
        }
        flip.on = 0;
        scr.ui_dirty |= UI_ALL;
    }
    if (down >> B_SEL & 1u)
        grab.moved = 0;
    if ((held >> B_PLAY & 1u || up) && (sel || algo)) {   /* PLAY held: the tempo */
        if (!ck.on)                          /* (a clock's: it is not ours to turn) */
            bpm10 = (uint32_t)clamp((int32_t)bpm10 + sel + 10 * algo, 400, 2400);
        tempo.used = 1;
        ui.tempo = 1;
        scr.ui_dirty |= UI_HEAD | UI_KNOBS;
        sel = algo = 0;
    }
    if (up) {
        if (!tempo.used && up == 1u)
            tap_beat(tap_ms);
        if (tempo.used)
            tap.any = 0;                     /* (the next tap starts anew) */
        tempo.used = 0;
        if (ui.tempo)
            scr.ui_dirty |= UI_KNOBS;
        ui.tempo = 0;
        scr.ui_dirty |= UI_HEAD;
    }
    if (AWAY(ui.face)) {                     /* those pages: ALGORITHM chooses there too, as on the others */
        sel += algo;
        algo = 0;
    }
    if (ui.face == FACE_SLOTS) {             /* the slots' page: the chain is out of reach */
        int asked = sl.ask;
        uint32_t was = sl.sel;
        if (sl.job) {                        /* (the save or the delete just asked for comes first: nothing else until then) */
            sel = 0;
            down = kdown = 0;
        }
        if (asked && (down || sel || kdown)) {   /* (whatever comes answers) */
            sl.ask = 0;
            scr.ui_dirty |= UI_HEAD | UI_KNOBS;
        }
        sl.sel = (uint32_t)clamp((int32_t)sl.sel + sel, 0, (int32_t)SEL_NEW);
        for (k = 0; k <= SEL_NEW; k++)
            if (kdown >> WK[k] & 1u)
                sl.sel = k;
        if (sel || kdown)
            scr.ui_dirty |= UI_KNOBS | UI_HEAD;
        if (down & (1u << B_SAVE | 1u << B_OCTUP) && asked) {
            ;                                /* (no: that, and nothing else) */
        } else if (sl.sel == SEL_NEW && down & (1u << B_SAVE | 1u << B_OCTDN)) {
            say("CHOOSE A SLOT FIRST");
        } else if (sl.sel != was && down & (1u << B_SAVE | 1u << B_OCTUP)) {
            say("PRESS IT AGAIN");           /* (both since the last picture: which came first, nobody knows) */
        } else if ((sl.sel == SEL_NEW || slot_empty(sl.sel)) && down >> B_OCTUP & 1u) {
            slots_new();
        } else if (down >> B_SAVE & 1u) {
            sl.job = JOB_SAVE;               /* (when the screen has taken its last part: run) */
            sl.at = (uint8_t)sl.sel;
        } else if (down >> B_OCTUP & 1u) {
            slots_load();
        } else if (down >> B_OCTDN & 1u) {
            if (sl.s[sl.sel].copy > 1u) {
                slot_word("SLOT ", sl.sel, " IS EMPTY");
            } else if (asked && !sel && !kdown) {
                sl.job = JOB_DELETE;
                sl.at = (uint8_t)sl.sel;
            } else {
                sl.ask = 1;
                ui.msg = 0;
                scr.ui_dirty |= UI_HEAD | UI_KNOBS;
            }
        } else if (down >> B_HOME & 1u) {
            ui.face = FACE_KNOBS;
            scr.ui_dirty |= UI_ALL;
        } else if (down >> B_GLO & 1u) {
            ui.face = FACE_SHOW;
            scr.ui_dirty |= UI_ALL;
        }
        sel = algo = 0;
        kdown = 0;
        down &= 1u << B_LFO | 1u << B_SEQ | 1u << B_ENV | 1u << B_REC | 1u << B_FX;
    } else if (ui.face == FACE_SHOW && !(down & (1u << B_GLO | 1u << B_SAVE))) {   /* what the screen shows */
        if (down >> B_HOME & 1u) {
            ui.face = FACE_KNOBS;
            scr.ui_dirty |= UI_ALL;
        }
        sel = algo = 0;
        kdown = 0;
        down &= 1u << B_LFO | 1u << B_SEQ | 1u << B_ENV | 1u << B_REC | 1u << B_FX;
    } else if (ui.face == FACE_FX && !(down & (1u << B_GLO | 1u << B_SAVE))) {   /* the effects */
        for (k = 0; k < FX_N; k++)
            if (kdown >> BK[k] & 1u)
                fx_press(k);
        if (sel) {                           /* the knobs for another one, unheard */
            fx.sel = (uint32_t)clamp((int32_t)fx.sel + sel, 0, (int32_t)FX_N - 1);
            scr.ui_dirty |= UI_KNOBS;
        }
        if (down & (1u << B_FX | 1u << B_HOME)) {
            ui.face = FACE_KNOBS;
            scr.ui_dirty |= UI_ALL;
        }
        if (down >> B_REC & 1u)
            scr.ui_dirty |= UI_ALL;          /* (another chain on the page) */
        sel = algo = 0;
        kdown = 0;
        down &= 1u << B_LFO | 1u << B_SEQ | 1u << B_ENV | 1u << B_REC;
    } else if (down & (1u << B_GLO | 1u << B_SAVE)) {   /* the slots (from the other pages too) */
        pick_end();
        gap_close();
        ui.face = FACE_SLOTS;
        sl.sel = sl.slot >= 0 ? (uint32_t)sl.slot : slot_free();
        sl.ask = 0;
        scr.ui_dirty |= UI_ALL;
        down &= 1u << B_REC;
        sel = algo = 0;
        kdown = 0;
    }
    if (ui.face == FACE_ENV) {               /* a free key: the target's from now on, and played */
        for (k = 0; k < NKEY; k++)
            if (kdown >> BK[k] & 1u) {
                env_set(k + 1u);
                fx_press(k);
            }
        kdown = 0;
    }
    fx_keys(keys);
    if (down >> B_FX & 1u) {                 /* the effects' page */
        pick_end();
        gap_close();
        ui.face = FACE_FX;
        scr.ui_dirty |= UI_ALL;
        sel = algo = 0;
        kdown = 0;
        down &= 1u << B_REC;
    }
    if (sel && held >> B_SEL & 1u) {
        sel_move(sel);
        sel = 0;
    }
    if (!(held >> B_SEL & 1u) && grab.moved) {
        const chain_t *u = &undo[ed][(undo_w[ed] + UNDO_N - 1u) % UNDO_N].c;
        for (k = 0; undo_n[ed] && u->n == ch[ed].n && k < u->n && u->ix[k] == ch[ed].ix[k]; k++)
            ;
        if (undo_n[ed] && k == ch[ed].n) {   /* back where it was: nothing to undo, and what there was to redo still is */
            undo_drop();
            undo[ed][undo_w[ed]] = grab.was;
            undo_n[ed] = grab.undos;
            redo_n[ed] = grab.redos;
            back.ok |= grab.back;
        }
        grab.moved = 0;
        scr.ui_dirty |= UI_CHAIN;
    }
    for (k = 0; k < GR_N; k++)
        if (kdown >> BK[k] & 1u)
            black_key(k);
    for (k = 0; k < 16u; k++)
        if (kdown >> WK[k] & 1u)
            white_key(k);
    if (oct.on && !(held >> B_OCTUP & 1u)) { /* let go: ALGORITHM turned meanwhile, that kind; only tapped on an empty
                                              * place, the kind added last to choose from */
        uint32_t take = oct.turned && pick.mode == PICK_ADD, first = oct.tap && !oct.turned && !pick.mode && ui.gap;
        oct.on = 0;
        if (take)
            pick_take();
        else if (first)
            pick_start(PICK_ADD);
    }
    if (down >> B_OCTUP & 1u) {
        if (pick.mode) {
            pick_take();
        } else if (ui.face == FACE_SEQ) {    /* a step more, as the last one */
            node_t *n = node_at(ch[ed].focus);
            k = seq_len(n);
            if (k < NSTEP && ui.whole) {     /* (its first: on, as it is without) */
                undo_mark(ST_MORE, LG_NP, k, 0);
                n->gate = (uint16_t)((n->gate & ((1u << k) - 1u)) | (k ? n->gate >> (k - 1u) & 1u : 1u) << k);
                n->glen++;
            } else if (k < NSTEP) {
                undo_mark(ST_MORE, ui.target, k, 0);
                n->step[ui.target][k] = k ? n->step[ui.target][k - 1u] : 0;
                n->len[ui.target]++;
            }
            scr.ui_dirty |= UI_KNOBS | UI_CHAIN;
        } else if (ch[ed].n >= LG_MAX) {
            say("FULL: 24 NODES");
        } else {
            oct.on = 1;
            oct.tap = ui.gap != GAP_NONE;
            oct.turned = 0;
            if (!ui.gap)
                ui.gap = GAP_OPEN;
            ui.face = FACE_KNOBS;
            scr.ui_dirty |= UI_ALL;
        }
    }
    if (down >> B_OCTDN & 1u) {
        if (pick.mode || ui.gap == GAP_OPEN) {
            pick_end();
            gap_close();
        } else if (ui.face == FACE_SEQ) {    /* a step less; none left: no list */
            node_t *n = node_at(ch[ed].focus);
            k = seq_len(n);
            if (k && ui.whole) {
                undo_mark(ST_LESS, LG_NP, 0, n->gate >> (k - 1u) & 1);
                n->glen--;
            } else if (k) {
                undo_mark(ST_LESS, ui.target, 0, n->step[ui.target][k - 1u]);
                n->len[ui.target]--;
            }
            scr.ui_dirty |= UI_KNOBS | UI_CHAIN;
        } else if (ui.face == FACE_LFO) {    /* (as on the ENV page: never the node, a press too many would cut it) */
            node_t *n = node_at(ch[ed].focus);
            if (n->lf[ui.target]) {
                undo_mark(ST_LFO, ui.target, n->lf[ui.target], 0);
                n->lf[ui.target] = LF_OFF;
                scr.ui_dirty |= UI_KNOBS | UI_CHAIN;
            } else {
                say("NO LFO HERE");
            }
        } else if (ui.face == FACE_ENV) {
            if (ui.whole ? node_at(ch[ed].focus)->oky : knob_key(node_at(ch[ed].focus), ui.target))
                env_set(0);
            else
                say("NO KEY HERE");
        } else if (ui.gap) {
            say("NO NODE HERE");
        } else if (chain_delete()) {
            focus_new();
        } else {
            say("THE SOURCE STAYS");
        }
    }
    if (down >> B_ARP & 1u) {
        const node_t *n = node_at(ch[ed].focus);
        pick_end();
        if (ui.gap) {
            say("NO NODE HERE");
        } else if (LG_GROUP(n->type) != GR_SOURCE) {
            flip.at = ch[ed].ix[ch[ed].focus];
            flip.id = n->id;
            flip.ms = plat_ms();
            flip.on = 1;
            scr.ui_dirty |= UI_ALL;
        } else {
            say("THE SOURCE STAYS");
        }
    }
    if (edit && !AWAY(ui.face)) {
        int older = (edit >> B_OCTDN & 1u) != 0;
        pick_end();
        if (older && back.ok) {
            slots_back();
        } else {
            static const char *const WORD[2][6] = {{"NOTHING TO REDO", "REDO", "REDO LFO", "REDO ENV", "REDO SEQ", "REDO SEQ"},
                                                   {"NOTHING TO UNDO", "UNDO", "UNDO LFO", "UNDO ENV", "UNDO SEQ", "UNDO SEQ"}};
            uint32_t did = undo_step(older);
            say(WORD[older][did]);
            ui.gap = GAP_NONE;
            if (did > ST_CHAIN + 1u) {       /* (that knob) */
                k = undo[ed][(undo_w[ed] + (older ? 0u : UNDO_N - 1u)) % UNDO_N].k;
                ui.whole = k == LG_NP && ui.face != FACE_LFO;   /* (elsewhere: for when ENV or SEQ opens) */
                if (k < LG_NP)
                    ui.target = (uint8_t)k;
            }
            focus_new();
        }
    }
    if (down & (1u << B_LFO | 1u << B_SEQ | 1u << B_ENV)) {
        uint32_t f = down >> B_LFO & 1u ? FACE_LFO : down >> B_SEQ & 1u ? FACE_SEQ : FACE_ENV;
        if (ui.face == FACE_FX)
            scr.ui_dirty |= UI_CHAIN;
        pick_end();
        if (ui.gap)
            say("NO NODE HERE");
        else if (nknobs(node_at(ch[ed].focus)->type))
            ui.face = ui.face == f ? FACE_KNOBS : (uint8_t)f;
        else
            say("NO KNOBS HERE");
        if (f == FACE_LFO)
            ui.whole = 0;                    /* (it is about a knob, the others after it too) */
        scr.ui_dirty |= UI_KNOBS | UI_HEAD;
    }
    if (down >> B_HOME & 1u) {
        pick_end();
        gap_close();
        ui.face = FACE_KNOBS;
        scr.ui_dirty |= UI_KNOBS | UI_HEAD;
    }
    if (down >> B_REC & 1u) {
        if (sent != ed)
            touched();
        sent = ed;
        scr.ui_dirty |= UI_HEAD;
    }
    if (sel) {
        uint32_t to = (uint32_t)clamp((int32_t)ch[ed].focus + (ui.gap && sel < 0) + sel, 0, (int32_t)ch[ed].n);
        pick_end();
        ui.gap = to == ch[ed].n ? GAP_END : GAP_NONE;
        if (ui.face == FACE_KINDS || ui.gap)
            ui.face = FACE_KNOBS;
        ch[ed].focus = (uint8_t)(to - (ui.gap ? 1u : 0u));
        focus_new();
    }
    if (algo) {
        if (!pick.mode && ui.face == FACE_LFO) {   /* those pages: another knob */
            ui.target = (uint8_t)clamp((int32_t)ui.target + algo, 0, (int32_t)nknobs(node_at(ch[ed].focus)->type) - 1);
            scr.ui_dirty |= UI_KNOBS;
        } else if (!pick.mode && (ui.face == FACE_ENV || ui.face == FACE_SEQ)) {   /* (after the knobs: the node's off and on) */
            const node_t *n = node_at(ch[ed].focus);
            int32_t nk = (int32_t)nknobs(n->type), to = clamp((ui.whole ? nk : (int32_t)ui.target) + algo, 0,
                                                             nk - (LG_GROUP(n->type) == GR_SOURCE));
            ui.whole = to == nk;
            if (to < nk)
                ui.target = (uint8_t)to;
            step_tap = 0;
            scr.ui_dirty |= UI_KNOBS | UI_HEAD;
        } else {
            if (!pick.mode && ui.gap) {      /* (its first click shows the kind added last) */
                if (ch[ed].n >= LG_MAX) {
                    say("FULL: 24 NODES");
                    algo = 0;
                } else {
                    pick_start(PICK_ADD);
                    algo -= algo > 0 ? 1 : -1;
                }
            } else if (!pick.mode) {
                pick_start(PICK_CHANGE);
            }
            if (algo)
                pick_turn(algo);
            oct.turned |= oct.on;
        }
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        uint32_t to = (uint32_t)clamp((int32_t)ed + e, 0, (int32_t)LG_BUFS - 1);
        intro_end();
        pick_end();
        if (to != ed) {
            ed = to;
            grab.moved = 0;
            ui.gap = GAP_NONE;
            ui.face = FACE_KNOBS;
            focus_new();
        }
    }
    for (k = 0; k < 4u; k++)
        if ((e = plat_enc((int)(EN_K1 + k))) != 0) {
            intro_end();
            knob_in(k, e, keys, held >> B_SEL & 1u);
        }
    {                                        /* the screen says what goes with SEL, with EDIT while it is held (that: also
                                              * whether it goes back to the patch before) */
        static uint32_t was, was_back;
        uint32_t now = held & (1u << B_SEL | 1u << B_EDIT);
        if (now != was && ui.face == FACE_KNOBS)
            scr.ui_dirty |= UI_KNOBS;
        if ((now ^ was) >> B_EDIT & 1u || (now >> B_EDIT & 1u && back.ok != was_back))
            scr.ui_dirty |= UI_HEAD;
        was = now;
        was_back = back.ok;
    }
    if (ui.face != FACE_SEQ || pick.mode)
        step_tap = 0;
    for (k = 0; step_tap && k < NSTEP; k++)  /* tapped, and let go */
        if (step_tap >> k & 1u && !(keys >> WK[k] & 1u)) {
            list_long(node_at(ch[ed].focus), ui.target, k + 1u);
            step_tap &= ~(1u << k);
            scr.ui_dirty |= UI_KNOBS | UI_CHAIN;
        }
    {                                        /* the SEQ page shows the step held; the header, whether there is a list, an LFO */
        static uint32_t was, was_hint;
        const node_t *n = node_at(ch[ed].focus);
        uint32_t h = ui.face == FACE_SEQ ? 1u + (seq_len(n) != 0u) : ui.face == FACE_LFO ? 3u + (n->lf[ui.target] != 0u) : 0u;
        if (ui.face == FACE_SEQ && keys != was)
            scr.ui_dirty |= UI_KNOBS;
        if (h != was_hint)
            scr.ui_dirty |= UI_HEAD;
        was = keys;
        was_hint = h;
    }
    if (ui.msg && (int32_t)(plat_ms() - ui.msg_until) >= 0) {
        ui.msg = 0;
        scr.ui_dirty |= UI_HEAD;
    }
    lights();
}

#ifdef PLAT_HOST
/* After every pass of input(): what undo is about (the chain; which knobs have an LFO, a key, how many steps) changed only
 * with a step of undo's, and the steps made since go back to just what was there, and on again to what is. `slips`: how
 * often not. `idle`: steps made that change nothing of it */
static uint32_t shape_of(uint32_t b)
{
    uint32_t i, k, h = 2166136261u;
    for (i = 0; i < ch[b].n; i++) {
        const node_t *n = &nodes[ch[b].ix[i]];
        h = (h ^ n->id) * 16777619u;
        h = (h ^ n->type) * 16777619u;
        h = (h ^ (uint32_t)(n->ky | n->oky << 8 | (uint32_t)n->glen << 16)) * 16777619u;
        for (k = 0; k < LG_NP; k++)
            h = (h ^ (uint32_t)((n->lf[k] != 0u) | n->len[k] << 1)) * 16777619u;
    }
    return h;
}
static void undo_check(void)
{
    static node_t nodes_[NNODES];
    static chain_t ch_[LG_BUFS];
    static undo_t undo_[LG_BUFS][UNDO_N];
    static uint32_t was[LG_BUFS], was_ed;
    uint32_t b, now = shape_of(ed), w = undo_w[ed], n = undo_n[ed], r = redo_n[ed], back_ok = back.ok, moved = grab.moved;
    int32_t steps = tally.steps, i;
    int bad = 0;
    if (tally.anew) {
        for (b = 0; b < LG_BUFS; b++)
            was[b] = shape_of(b);
        tally.anew = 0;
        tally.steps = 0;
        was_ed = ed;
        return;
    }
    if (was_ed == ed && (moved || (!steps && now == was[ed])))
        return;                              /* (SEL still held: its step is not whole yet) */
    if (was_ed != ed) {                      /* (another buffer: what was made was in the one before) */
        bad = shape_of(was_ed) != was[was_ed] && !steps;
    } else if (steps < 0 ? (uint32_t)-steps > r : (uint32_t)steps > n) {
        bad = steps > 0 && n < UNDO_N && n < (uint32_t)steps;
    } else {
        memcpy(nodes_, nodes, sizeof nodes);
        memcpy(ch_, ch, sizeof ch);
        memcpy(undo_, undo, sizeof undo);
        for (i = 0; i < steps; i++)
            undo_step(1);
        for (i = 0; i > steps; i--)
            undo_step(0);
        bad = shape_of(ed) != was[ed];
        for (i = 0; i < steps; i++)
            undo_step(0);
        for (i = 0; i > steps; i--)
            undo_step(1);
        bad |= (shape_of(ed) != now) << 1 | (undo_w[ed] != w || undo_n[ed] != n || redo_n[ed] != r) << 2;
        sim.idle += steps > 0 && now == was[ed];
        memcpy(nodes, nodes_, sizeof nodes);
        memcpy(ch, ch_, sizeof ch);
        memcpy(undo, undo_, sizeof undo);
        undo_w[ed] = w, undo_n[ed] = n, redo_n[ed] = r;
        back.ok = (uint8_t)back_ok;
        grab.moved = (uint8_t)moved;
    }
    if (bad) {
        sim.slips++;
        printf("  undo_check: %d (steps %d, undo %u, redo %u, face %d)\n", bad, (int)steps, (unsigned)n, (unsigned)r, ui.face);
    }
    for (b = 0; b < LG_BUFS; b++)
        was[b] = shape_of(b);
    was_ed = ed;
    tally.steps = 0;
}
/* With nothing left to send: the panel on the screen is what a whole new one would be. `stale`: how often not. The strip
 * of the bars is left out (an LFO moves it, 15 times a second) */
static void panel_check(void)
{
    static uint16_t now[240u * (240u - PIC_H)];
    uint32_t y, x, bars = HEAD_H + CHAIN_H + BARS_Y;
    if (intro.on || sl.job || scr.left || scr.ui_dirty & UI_ALL || !lcd_free() || plat_ms() - sim.look < 30u)
        return;
    sim.look = plat_ms();
    ui_copy = now;
    ui_draw(UI_HEAD);
    ui_draw(UI_CHAIN);
    ui_draw(UI_KNOBS);
    ui_copy = 0;
    for (y = 0; y < 240u - PIC_H; y++)
        for (x = 0; x < 240u; x++)
            if (now[y * 240u + x] != ui_shown[y * 240u + x] && !(y >= bars && y < bars + 4u)) {
                sim.stale++;
                printf("  panel_check: row %u, column %u (face %d) at %u ms\n", (unsigned)y, (unsigned)x, ui.face, (unsigned)plat_ms());
                memcpy(ui_shown, now, sizeof now);   /* (told once) */
                return;
            }
}
#endif

/* ---------------------------------------------------------------- contract --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    (void)master_q12;
    for (i = 0; i < 2u * n; i++)             /* silent, for now */
        lr[i] = 0;
}

void app_panic(void) {}

void app_init(void)
{
    uint32_t i, k;
    plat_cpu2_set(1);                        /* the one time it may start (fallback: one core if it cannot) */
    vid.held = -1;
    vid.q = VQ_MAX;
    lg_init();
    for (i = 0; i < LG_BUFS; i++) {
        cur[i] = i;
        made[i].n = 0;
    }
    spare = LG_BUFS;
    for (i = 0; i <= LG_BUFS; i++)           /* black: no brightness, no colour */
        for (k = FB_N; k < FB_BYTES; k++)
            pict[i][k] = 128u;
    gray = (1u << LG_BUFS) - 1u;
    bpm10 = 1200u;                           /* (the simulator starts again without clearing anything) */
    beat = beat_rest = beat_cut = 0.0f;
    lap = 0;
    bufs_drawn = 0;
    ck.on = ck.start = 0;
    ck.beat_t = ck_now();
    tap.any = 0;
    for (i = 0; i < LG_BUFS; i++)
        undo_none(i);
    sent = 0;
    chains_first();
    ui.group = GR_GEOMETRY;
    ui.face = FACE_KNOBS;
    ui.gap = GAP_NONE;
    ui.target = ui.whole = 0;
    ui.msg = 0;
    fx_reset();
    pick.mode = PICK_NONE;
    oct.on = 0;
    sl.job = JOB_NONE;
    sl.ask = 0;
    sl.sel = 0;
    slots_boot();
    over[OVER_TOP].w = over[OVER_LOW].w = 0; /* (from the first second's figures on) */
    intro.on = 0;
    intro.left = 0;
    intro.armed = 1;
#ifdef PLAT_HOST
    intro.armed = sim.intro;                 /* (`splash 1`) */
    sim.hold_on = 0;
#endif
}

void app_splash(void)                        /* first thing at a start, before app_init: the line of light */
{
    logo_src_t s = {.work = IN_WORK};
    uint32_t b;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    logo_frame(-1.0f, &s);
    for (b = 2; b < 4u; b++) {               /* (rows 80 .. 159: all of it) */
        logo_rows(b * IN_ROWS, IN_ROWS, 0, 1, IN_BAND(b), 0);
        lcd_blit(0, b * IN_ROWS, 240, IN_ROWS, IN_BAND(b));
    }
}

void app_say(const char *a, const char *b) { (void)a, (void)b; }

void app_ui_init(void)
{
    if (!intro.armed)                        /* (else the line of light stays) */
        lcd_fill(0, 0, 240, 240, C_BLACK);
    pan_find();
    scr.t_sec = plat_ticks24();
    frame_dt();
    scr.ui_dirty = UI_ALL;
    if (intro.armed) {
        intro.armed = 0;                     /* (once a start: this comes again after an update refused) */
        intro_start();
    }
}

static void clock_in(void)                   /* the MIDI clock, and what shows it */
{
    if (ck_poll())
        scr.ui_dirty |= UI_HEAD | (ui.tempo ? UI_KNOBS : 0u);
}

static void ck_held(uint32_t from)           /* the flash was written from then (plat_ms) till now: the computer held
                                              * its clocks back too, and they come only now, all at once: not lost,
                                              * and so many more may be off the line. (Take what has come before the
                                              * writing: one on time, taken after it, would end that allowance) */
{
    uint32_t now = plat_ms();
    ck.ms = now;
    if (now - from > ck.held)
        ck.held = now - from;
    if (ck.on)
        ck.bad -= (int32_t)((float)(now - from) * (1000.0f * (float)PLAT_TICKS_PER_US) / ck.gap);
}

static void run(void)                        /* every pass of the main loop: the input, the screen; a picture every
                                              * 1/30 s */
{
    uint32_t t0, now3;
#ifdef PLAT_HOST
    if (sim.hold_on) {                       /* `hold MS`: nothing meanwhile, as while the flash is written */
        if ((int32_t)(plat_ms() - sim.hold_until) < 0)
            return;
        sim.hold_on = 0;
        ck_held(sim.hold_from);
    }
#endif
    clock_in();
    input();
#ifdef PLAT_HOST
    undo_check();
#else
    if (plat_console_read() == 'b')
        bench_at = 0;
#endif
    bench_step();
    if (intro.on) {
        intro_pass();
        scr_second();
        out_flush();
        return;
    }
    if (show.keep && !scr.left && lcd_free()) {
        show.keep = 0;
        clock_in();
        t0 = plat_ms();
        journal_add(SHOW_MARK | show.on, 1);
        ck_held(t0);
    }
    if (sl.job && !scr.left && lcd_free()) { /* (a picture half sent would stand there all the while) */
        uint32_t job = sl.job;
        sl.job = JOB_NONE;
        clock_in();
        t0 = plat_ms();
        if (job == JOB_SAVE)
            slots_save((uint8_t *)band_px);
        else if (job == JOB_DELETE)
            slots_delete();
        else if (sl.slot >= 0)
            journal_add((uint32_t)sl.slot, 1);
        ck_held(t0);
    }
    now3 = plat_ms() * 3u;                   /* (thirds of a millisecond: 100 a picture) */
    if (now3 - pic_t3 >= 100u) {
        pic_t3 = now3 - pic_t3 >= 200u ? now3 : pic_t3 + 100u;   /* (late: from now) */
        t0 = plat_ticks24();
        clock_in();                          /* (a save may have been in between) */
        make_frame();
        t0 = plat_ticks24() - t0;
        scr.c0_acc += t0;
        scr.rnd += ((int32_t)(t0 / PLAT_TICKS_PER_US) - scr.rnd) / 8;
        scr.fresh = 1;
        pics++;
        if (pics & 1u && bars_move())        /* (15 a second) */
            scr.ui_dirty |= UI_BARS;
        if (cam_on())
            video_step();
        else
            vid.held = -1;
    }
    scr_feed();
#ifdef PLAT_HOST
    panel_check();
#endif
    scr_second();
    out_flush();
}

void app_frame(void)
{
    run();
#ifdef PLAT_HOST
    sim.unfree |= ld.in != LD_FREE;
#endif
}
void app_input_only(void) { app_frame(); }

#ifdef PLAT_HOST
static int save(const char *path, int jpeg)  /* the picture sent out: `jpeg PATH` as the camera gets it, `ppm PATH` as
                                              * the buffer has it (320 x 180 both) */
{
    static uint8_t out[PLAT_VIDEO_MAX];
    const uint8_t *px = pict[cur[sent]];
    FILE *f = fopen(path, "wb");
    int32_t n = jpeg ? encode(out, sizeof out) : 0;
    uint32_t x, y;
    if (!f)
        return 0;
    if (jpeg && n > 0)
        fwrite(out, 1, (size_t)n, f);
    if (!jpeg) {
        fprintf(f, "P6\n%u %u\n255\n", FB_W * 2u, FB_H * 2u);
        for (y = 0; y < FB_H * 2u; y++)
            for (x = 0; x < FB_W * 2u; x++) {
                const uint8_t *p = px + y / 2u * FB_W + x / 2u, *c = px + FB_N + y / 2u * FB_W + (x / 2u & ~1u);
                float cb = (float)c[0] - 128.0f, cr = (float)c[1] - 128.0f, v[3];
                uint32_t k;
                v[0] = (float)p[0] + 1.402f * cr;
                v[1] = (float)p[0] - 0.344136f * cb - 0.714136f * cr;
                v[2] = (float)p[0] + 1.772f * cb;
                for (k = 0; k < 3u; k++)
                    fputc((int)fm_clampf(v[k] + 0.5f, 0.0f, 255.0f), f);
            }
    }
    fclose(f);
    return !jpeg || n > 0;
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "slowlcd"))
        sim.lcd_ms = (uint32_t)atoi(a);
    else if (!strcmp(cmd, "cam"))
        sim.nocam = !atoi(a);
    else if (!strcmp(cmd, "hold")) {
        sim.hold_on = 1;
        sim.hold_from = plat_ms();
        sim.hold_until = sim.hold_from + (uint32_t)atoi(a);
    } else if (!strcmp(cmd, "through"))
        fx_through = atoi(a) != 0;
    else if (!strcmp(cmd, "figures")) {
        uint32_t i, v = (uint32_t)atoi(a);   /* the first core's four in one number, two digits each; the second's */
        sim.figures = 1;
        for (i = LD_WAIT; i >= LD_DRAW; i--, v /= 100u)
            scr.pc[i] = v % 100u;
        v = (uint32_t)atoi(b);
        scr.pc1[0] = v / 100u;
        scr.pc1[1] = v % 100u;
        scr.two = v != 0;
        scr.pic10 = scr.usb10 = (uint32_t)atoi(c);
        scr.ui_dirty |= UI_OVER;
    } else if (!strcmp(cmd, "splash")) {
        sim.intro = atoi(a) != 0;
        if (sim.intro) {
            app_splash();
            intro_start();
        }
    } else if (!strcmp(cmd, "beat"))
        beat = (float)atof(a), lap = 0;
    else if (!strcmp(cmd, "refresh"))
        pan.ok = atoi(a) != 0;
    else if (!strcmp(cmd, "bench"))
        for (bench_at = 0; LG_GROUP(bench_at) < GR_N;)
            bench_step();
    else if (!strcmp(cmd, "jpeg") || !strcmp(cmd, "ppm"))
        printf("  %s %s\n", save(a, cmd[0] == 'j') ? "wrote" : "could not write", a);
    else
        return 0;
    return 1;
}

static int contrast(void)                    /* the buffer worked on: its brightest less its darkest */
{
    const uint8_t *px = pict[cur[ed]];
    uint32_t i, lo = 255, hi = 0;
    for (i = 0; i < FB_N; i++) {
        lo = px[i] < lo ? px[i] : lo;
        hi = px[i] > hi ? px[i] : hi;
    }
    return (int)(hi - lo);
}
static int sum(void)                         /* a number for its picture: the same, the same picture (surely enough) */
{
    const uint8_t *px = pict[cur[ed]];
    uint32_t i, h = 2166136261u;
    for (i = 0; i < FB_BYTES; i++)
        h = (h ^ px[i]) * 16777619u;
    return (int)(h & 0x7FFFFFFFu);
}
static int brightest(void)
{
    const uint8_t *px = pict[cur[ed]];
    uint32_t i, hi = 0;
    for (i = 0; i < FB_N; i++)
        hi = px[i] > hi ? px[i] : hi;
    return (int)hi;
}
static uint32_t out_sum(uint32_t *hi)         /* the same for the picture as it goes out, the effects on it; its brightest */
{
    static uint8_t t[16u * FB_W];
    uint32_t y, i, h = 2166136261u;
    *hi = 0;
    for (y = 0; y < FB_H; y += 2u) {
        const uint8_t *px = pict[cur[sent]];
        if (fx_cam.on)
            lg_out_rows(&fx_cam, px, y, 2, t);
        for (i = 0; i < 4u * FB_W; i++) {
            uint32_t v = fx_cam.on ? t[i] : px[(i < 2u * FB_W ? y * FB_W : FB_N + (y - 2u) * FB_W) + i];
            h = (h ^ v) * 16777619u;
            if (i < 2u * FB_W && v > *hi)
                *hi = v;
        }
    }
    return h & 0x7FFFFFFFu;
}
static int chains_fine(void)                 /* every chain a chain, every node in one place */
{
    uint32_t b, i, k;
    uint8_t used[NNODES] = {0};
    for (b = 0; b < LG_BUFS; b++) {
        if (!chain_ok(&ch[b]))
            return 0;
        for (i = 0; i < ch[b].n; i++) {
            const node_t *n = &nodes[ch[b].ix[i]];
            if (used[ch[b].ix[i]]++)
                return 0;
            for (k = 0; k < LG_NP; k++)
                if (n->p[k] < lg_def(n->type)->p[k].lo || n->p[k] > lg_def(n->type)->p[k].hi || n->len[k] > NSTEP
                    || decay_of(n, k) > DECAY_MAX || (knob_key(n, k) && lg_def(n->type)->p[k].kind == PK_NONE)
                    || n->to[k] > lg_def(n->type)->p[k].hi - lg_def(n->type)->p[k].lo
                    || n->to[k] < lg_def(n->type)->p[k].lo - lg_def(n->type)->p[k].hi)
                    return 0;
            if (n->off > 1u || n->oky > NKEY || ((n->oky || n->glen) && LG_GROUP(n->type) == GR_SOURCE) || n->glen > NSTEP
                || n->gfast >= NFAST || n->goff >= HUNDREDTH)
                return 0;
        }
    }
    return 1;
}

static uint32_t patch_sum(void)              /* (without the buffer worked on: a load goes to the output's) */
{
    static uint8_t im[PATCH_MAX];
    uint32_t len = patch_pack(im);
    return len ? crc32(im + 1, len - 1u) : 0u;
}

int app_expect(const char *what, int *got)
{
    static int kept;
    static uint32_t patch_kept, out_kept;
    uint32_t hi;
    const chain_t *c = &ch[ed];
    if (what[0] && what[1] >= '0' && what[1] <= '9' && strchr("tovfrablqxshpkeycmdwugjzi", what[0])) {
        uint32_t v = (uint32_t)atoi(what + 1), i, k;
        const node_t *n;
        const char *a = strchr("topycgji", what[0]);
        i = a ? v : what[0] == 'q' ? v / 1000u : what[0] == 'z' ? v / 100u : v / 10u;
        k = a ? 0u : what[0] == 'q' ? v / 100u % 10u % LG_NP : v % 10u % LG_NP;
        *got = -1;
        if (i >= c->n)
            return 1;
        n = &nodes[c->ix[i]];
        switch (what[0]) {
        case 't': *got = n->type; break;
        case 'o': *got = n->off; break;
        case 'p': *got = (int)(n->ph[0] * 10.0f); break;
        case 'y': *got = n->oky; break;
        case 'g': *got = (int)movers(n); break;
        case 'i': *got = !node_off(n) && !gate_off(n); break;   /* it is in the picture now (its branch aside) */
        case 'j': *got = n->glen; break;     /* its own list: how long; z102: node 1, step 2: on */
        case 'z': *got = v % 100u && v % 100u <= n->glen ? (int)(n->gate >> (v % 100u - 1u) & 1u) : -1; break;
        case 'c': {
            uint8_t by[LG_MAX];
            cut_by(c, by);
            *got = by[i] == LG_MAX ? -1 : by[i];
            break;
        }
        case 'v': *got = n->p[k]; break;
        case 'k': *got = (int)knob_key(n, k); break;
        case 'e': *got = n->to[k]; break;
        case 'd': *got = (int)decay_of(n, k); break;
        case 'm': {
            float l = key_level(n, k);
            *got = l > 0.0f ? l < 1.0f ? 1 : 2 : 0;
            break;
        }
        case 'f': *got = n->lf[k]; break;
        case 'r': *got = n->lr[k]; break;
        case 'a': *got = knob_near(n, k, n->le[0][k]); break;
        case 'b': *got = knob_near(n, k, n->le[1][k]); break;
        case 'l': *got = n->len[k]; break;
        case 's': *got = n->smooth[k]; break;
        case 'h': *got = n->offset[k]; break;
        case 'u': *got = (int)(RATE_BEATS[n->lr[k]] * 4.0f); break;   /* its LFO's cycle, in quarters of a beat */
        case 'w': *got = (int)(FAST[n->fast[k]] * 96.0f + 0.5f); break;   /* fast, in 96ths of a step a beat */
        case 'x': *got = (int)fm_floorf(knob_at(n, k, &lg_def(n->type)->p[k]) + 0.5f); break;
        default: *got = v % 100u && v % 100u <= n->len[k] ? (int)step_at(n, k, v % 100u - 1u) : -1; break;
        }
        return 1;
    }
    if (!strcmp(what, "n"))
        *got = c->n;
    else if (!strcmp(what, "focus"))
        *got = c->focus;
    else if (!strcmp(what, "end"))
        *got = ui.gap && c->focus == c->n - 1u;
    else if (!strcmp(what, "gap"))
        *got = ui.gap;
    else if (!strcmp(what, "slot"))          /* 1..4; 0 none */
        *got = (int)sl.slot + 1;
    else if (!strcmp(what, "slotsel"))
        *got = (int)sl.sel + 1;
    else if (!strcmp(what, "slotask"))       /* 1: OCT- again deletes it */
        *got = sl.ask;
    else if (!strcmp(what, "slots"))
        *got = (sl.s[0].copy < 2u) | (sl.s[1].copy < 2u) << 1 | (sl.s[2].copy < 2u) << 2 | (sl.s[3].copy < 2u) << 3;
    else if (!strcmp(what, "show"))          /* fps small 1, in full 2 + load 8, 4 + MASTER 16 */
        *got = show.on;
    else if (!strcmp(what, "fx"))            /* bit: that effect is on (its black key's place) */
        *got = (int)fx.on;
    else if (!strcmp(what, "fxsel"))
        *got = (int)fx.sel;
    else if (!strcmp(what, "fxval"))         /* K1 of that one, K2 */
        *got = fx.v[fx.sel][0];
    else if (!strcmp(what, "fxval2"))
        *got = fx.v[fx.sel][1];
    else if (!strcmp(what, "freeze"))
        *got = fx.stopped ? 2 : fx.slow > 0.0f;
    else if (!strcmp(what, "keyhits"))
        *got = (int)key_hits;
    else if (!strcmp(what, "beat"))          /* whole ones */
        *got = (int)beat;
    else if (!strcmp(what, "fxbeat"))        /* tenths of a beat what goes out is away from the true one */
        *got = (int)fm_floorf(fx.off * 10.0f + 0.5f);
    else if (!strcmp(what, "fxbeats"))       /* whole ones */
        *got = (int)fm_floorf(fx.off + 0.5f);
    else if (!strcmp(what, "outkeep"))       /* always 0: what goes out now is what to compare with */
        out_kept = out_sum(&hi), *got = 0;
    else if (!strcmp(what, "outchanged"))
        *got = out_sum(&hi) != out_kept;
    else if (!strcmp(what, "dim"))           /* the light of what goes out, MASTER and BLACK: 256 as it is */
        *got = (int)out_dim();
    else if (!strcmp(what, "outfx"))         /* 1: it goes the effects' way (work), 0: as it is */
        *got = fx_cam.on;
    else if (!strcmp(what, "outbright"))
        *got = (out_sum(&hi), (int)hi);
    else if (!strcmp(what, "over"))          /* the figures over the picture: so many of its pixels */
        *got = over[OVER_TOP].w * over[OVER_TOP].h + over[OVER_LOW].w * over[OVER_LOW].h;
    else if (!strcmp(what, "unfree"))
        *got = sim.unfree;
    else if (!strcmp(what, "back"))
        *got = back.ok;
    else if (!strcmp(what, "patchkeep"))     /* always 0: the patch now is the one to compare with */
        patch_kept = patch_sum(), *got = 0;
    else if (!strcmp(what, "patchchanged"))  /* 1: a chain, a knob, the output or the tempo is another */
        *got = patch_sum() != patch_kept;
    else if (!strcmp(what, "buf"))
        *got = (int)ed;
    else if (!strcmp(what, "out"))
        *got = (int)sent;
    else if (!strcmp(what, "used"))
        *got = (int)bufs_used();
    else if (!strcmp(what, "fine"))
        *got = chains_fine();
    else if (!strcmp(what, "fails"))
        *got = (int)lg_fails;
    else if (!strcmp(what, "ops"))           /* how many operations the last picture made took */
        *got = (int)lg_ops();
    else if (!strcmp(what, "kept"))          /* pictures not made again (nothing in them had moved) since the last look */
        *got = (int)kept_n, kept_n = 0;
    else if (!strcmp(what, "group"))
        *got = (int)ui.group;
    else if (!strcmp(what, "pick"))
        *got = pick.mode;
    else if (!strcmp(what, "cand"))
        *got = (int)(pick.group << 4 | pick.k);
    else if (!strcmp(what, "face"))
        *got = ui.face;
    else if (!strcmp(what, "target"))        /* (4: the ENV or SEQ page is about the node's off and on) */
        *got = (ui.face == FACE_ENV || ui.face == FACE_SEQ) && ui.whole ? (int)LG_NP : ui.target;
    else if (!strcmp(what, "undos"))
        *got = (int)undo_n[ed];
    else if (!strcmp(what, "redos"))
        *got = (int)redo_n[ed];
    else if (!strcmp(what, "slips"))         /* changes undo did not count, or did not take back just so (undo_check) */
        *got = (int)sim.slips;
    else if (!strcmp(what, "idle"))          /* its steps that change nothing */
        *got = (int)sim.idle;
    else if (!strcmp(what, "stale"))         /* the panel was not what a whole new one would be (panel_check) */
        *got = (int)sim.stale;
    else if (!strcmp(what, "keylights"))     /* so many keys have a light, in full or dim */
        *got = __builtin_popcount(sim.keylights);
    else if (!strcmp(what, "keylit")) {      /* the white key lit in full, the first of them (-1: none) */
        for (*got = 0; *got < 16 && !(sim.keylit >> WK[*got] & 1u);)
            ++*got;
        *got = *got < 16 ? *got : -1;
    } else if (!strcmp(what, "bpm"))
        *got = (int)bpm10;
    else if (!strcmp(what, "clock"))         /* 1: a MIDI clock carries the beat */
        *got = ck.on;
    else if (!strcmp(what, "beat100"))       /* the beat at this moment, in hundredths */
        *got = (int)(beat_now() * 100.0f + 0.5f);
    else if (!strcmp(what, "contrast"))
        *got = contrast();
    else if (!strcmp(what, "flat"))          /* 1: next to nothing to see */
        *got = contrast() < 60;
    else if (!strcmp(what, "brightest"))
        *got = brightest();
    else if (!strcmp(what, "keep"))          /* always 0: the picture now is the one to compare with */
        kept = sum(), *got = 0;
    else if (!strcmp(what, "changed"))       /* 1: it is another picture than the kept one */
        *got = sum() != kept;
    else if (!strcmp(what, "gray"))
        *got = (int)(gray >> ed & 1u);
    else if (!strcmp(what, "pics"))
        *got = (int)pics;
    else if (!strcmp(what, "splash"))        /* 1: the start's wordmark goes on */
        *got = intro.on;
    else if (!strcmp(what, "vframes"))
        *got = vid.encoded > 0;
    else if (!strcmp(what, "vover"))
        *got = (int)vid.over;
    else if (!strcmp(what, "vlost"))
        *got = (int)vid.lost;
    else if (!strcmp(what, "vq"))
        *got = (int)vid.q;
    else if (!strcmp(what, "uidirty"))
        *got = (int)scr.ui_dirty;
    else if (!strcmp(what, "mixed"))         /* bands that were not of the picture whose first band went */
        *got = (int)sim.mixed;
    else if (!strcmp(what, "met"))           /* pictures the panel's refresh overtook (`refresh 1`) */
        *got = (int)pan.met;
    else if (!strcmp(what, "lcdbehind"))
        *got = scr.bands + 6u < 3u * pics;
    else
        return 0;
    return 1;
}
#endif
