/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-202's sequencer: two channels of steps in one memory of 2600, as a micro composer keeps them: each step a pitch
 * (or a rest), a STEP TIME (till the next one), a GATE TIME (how long it sounds), ACCENT and PORTAMENTO. 24 ticks are a
 * quarter note. GATE = STEP is legato: the gate stays up, the next pitch does not start the envelope again (the same
 * pitch: a tie). Channel 1 fills the memory from the bottom, channel 2 from the top: they share what is free.
 *
 * seq_tick() runs in the audio ISR; the editing functions run in the main loop, with the interrupts off while they move
 * steps. A step is 4 bytes, written at once. */
#pragma once

#define SEQ_MAX 2600u
#define STEP_ACC 1u
#define STEP_POR 2u
typedef struct { uint8_t pitch, step, gate, fl; } step_t;   /* pitch 0: a rest */

static step_t seq_mem[SEQ_MAX];
static volatile uint32_t seq_len[2];
static volatile uint32_t seq_cycle = 1;         /* 1: each channel loops on its own length */
static volatile int32_t seq_transpose;          /* semitones, both channels */
static volatile uint32_t seq_rec;               /* 0, or 1 + the channel being recorded in real time: it does not play */
static volatile uint32_t seq_pos[2];            /* the step that plays now (the screen) */

static step_t *seq_at(uint32_t ch, uint32_t i) { return ch ? &seq_mem[SEQ_MAX - 1u - i] : &seq_mem[i]; }
static uint32_t seq_free(void) { return SEQ_MAX - seq_len[0] - seq_len[1]; }

/* ---- the ISR's side */
static struct { uint32_t idx, wait, gl, on, note, done; } sp[2];
static void seq_note(uint32_t ch, uint32_t on, uint32_t note, uint32_t fl, uint32_t legato);   /* the app plays it */

static void seq_off(uint32_t ch)
{
    if (sp[ch].on) { sp[ch].on = 0; seq_note(ch, 0, sp[ch].note, 0, 0); }
}
static void seq_rewind(void)
{
    uint32_t c;
    for (c = 0; c < 2u; c++) { seq_off(c); sp[c].idx = sp[c].wait = sp[c].gl = sp[c].done = 0; seq_pos[c] = 0; }
}
static uint32_t seq_tick(uint32_t tick)         /* returns 1 when both channels have ended (CYCLE off) */
{
    uint32_t c, live = 0;
    if (tick == 0u) seq_rewind();
    for (c = 0; c < 2u; c++) {
        step_t s;
        uint32_t n = seq_len[c];
        if (seq_rec == c + 1u) { seq_off(c); live = 1; continue; }
        if (!n) { seq_off(c); continue; }
        if (sp[c].done) continue;
        live = 1;
        if (sp[c].gl) sp[c].gl--;
        if (sp[c].wait) sp[c].wait--;
        if (sp[c].wait) {                       /* inside a step: its gate ends */
            if (!sp[c].gl) seq_off(c);
            continue;
        }
        if (sp[c].idx >= n) {
            if (!seq_cycle) { seq_off(c); sp[c].done = 1; continue; }
            sp[c].idx = 0;
        }
        s = *seq_at(c, sp[c].idx);
        seq_pos[c] = sp[c].idx++;
        sp[c].wait = s.step ? s.step : 1u;
        if (s.pitch && s.gate) {
            int32_t p = (int32_t)s.pitch + seq_transpose;
            uint32_t was = sp[c].on, old = sp[c].note, note = (uint32_t)(p < 1 ? 1 : p > 127 ? 127 : p);
            sp[c].on = 1; sp[c].note = note; sp[c].gl = s.gate;
            seq_note(c, 1, note, s.fl, was ? old + 1u : 0u);
        } else { seq_off(c); sp[c].gl = 0; }
    }
    return !live;
}

/* ---- editing (main loop) */
static void seq_put(uint32_t ch, uint32_t i, step_t s)
{
    if (!s.step) s.step = 1;
    if (s.gate > s.step) s.gate = s.step;
    *seq_at(ch, i) = s;
}
static int seq_insert(uint32_t ch, uint32_t i, step_t s)   /* before step i (i = the length: at the end); 0 done, -1 full */
{
    uint32_t k, n = seq_len[ch];
    if (!seq_free() || i > n) return -1;
    fm1_irq_off();
    for (k = n; k > i; k--) *seq_at(ch, k) = *seq_at(ch, k - 1u);
    seq_put(ch, i, s);
    seq_len[ch] = n + 1u;
    fm1_irq_on();
    return 0;
}
static void seq_delete(uint32_t ch, uint32_t i)
{
    uint32_t k, n = seq_len[ch];
    if (i >= n) return;
    fm1_irq_off();
    for (k = i; k + 1u < n; k++) *seq_at(ch, k) = *seq_at(ch, k + 1u);
    seq_len[ch] = n - 1u;
    fm1_irq_on();
}

/* ---- recording in real time (main loop): keys write pitch and time; TAP times the pitches that are already there */
static struct {
    uint32_t state;                             /* 0 off, 1 waiting for the first hit, 2 recording */
    uint32_t ch, tap, i, t0, on, held, base;    /* the step being timed, its start (ticks), its key-down tick, held */
    uint32_t grid;
} rec;

static uint32_t rec_q(uint32_t t) { return (t + rec.grid / 2u) / rec.grid * rec.grid; }

static void rec_begin(uint32_t ch, uint32_t grid)
{
    rec.state = 1; rec.ch = ch; rec.grid = grid ? grid : 1u; rec.held = 0; rec.i = 0; rec.tap = 0;
}
static void rec_close(uint32_t len)             /* the step being timed is len ticks long: rests take what is over 192 */
{
    step_t s = *seq_at(rec.ch, rec.i), r = {0, 0, 0, 0};
    uint32_t one = len > 192u ? 192u : len ? len : 1u;
    if (rec.held) s.gate = (uint8_t)one;        /* still down: legato */
    s.step = (uint8_t)one;
    if (s.gate > one) s.gate = (uint8_t)one;
    if (!s.gate) s.gate = 1;
    seq_put(rec.ch, rec.i, s);
    for (len -= len < one ? len : one; len; len -= one) {
        one = len > 192u ? 192u : len;
        r.step = (uint8_t)one;
        if (seq_insert(rec.ch, rec.i + 1u, r)) return;
        rec.i++;
    }
}
static void rec_hit(uint32_t t, uint32_t note)  /* note 0: TAP. t: ticks since the downbeat after the count-in */
{
    uint32_t q = rec_q(t);
    step_t s = {(uint8_t)note, 24, 12, 0};
    if (!rec.state) return;
    if (rec.state == 1u) {
        rec.tap = !note;
        if (rec.tap && !seq_len[rec.ch]) return;
        rec.state = 2; rec.i = 0; rec.base = 0;
        if (rec.tap) rec.base = q;              /* the first tap is the beginning */
        else {
            uint32_t lead = q;
            seq_len[rec.ch] = 0;
            while (lead) {                      /* silence before the first key */
                step_t r = {0, (uint8_t)(lead > 192u ? 192u : lead), 0, 0};
                if (seq_insert(rec.ch, seq_len[rec.ch], r)) break;
                rec.i++; lead -= r.step;
            }
            if (seq_insert(rec.ch, rec.i, s)) { rec.state = 0; return; }
        }
    } else {
        if (q <= rec.t0) {                      /* on the same grid line: the newer key counts */
            if (note) { seq_at(rec.ch, rec.i)->pitch = (uint8_t)note; rec.on = t; rec.held = 1; }
            return;
        }
        rec_close(q - rec.t0);
        rec.i++;
        if (rec.tap) {
            while (rec.i < seq_len[rec.ch] && !seq_at(rec.ch, rec.i)->pitch) seq_delete(rec.ch, rec.i);   /* old rests go */
            if (rec.i >= seq_len[rec.ch]) { rec.i--; rec.held = 0; rec.state = 3; return; }                /* no pitch left */
        } else if (seq_insert(rec.ch, rec.i, s)) { rec.i--; rec.held = 0; rec.state = 3; return; }           /* memory full */
    }
    if (rec.tap) while (rec.i < seq_len[rec.ch] && !seq_at(rec.ch, rec.i)->pitch) seq_delete(rec.ch, rec.i);
    rec.t0 = q; rec.on = t; rec.held = 1;
}
static void rec_release(uint32_t t)
{
    uint32_t g;
    if (rec.state != 2u || !rec.held) return;
    g = t > rec.on ? t - rec.on : 1u;
    seq_at(rec.ch, rec.i)->gate = (uint8_t)(g > 192u ? 192u : g);
    rec.held = 0;
}
static void rec_end(uint32_t t)                 /* the last step fills its bar */
{
    if (rec.state == 2u && rec.i < seq_len[rec.ch]) {
        uint32_t s0 = rec.t0 - rec.base, e = t > rec.base ? t - rec.base : 0u;
        (void)e;
        rec_close((s0 / 96u + 1u) * 96u - s0);
    }
    rec.state = 0;
}
