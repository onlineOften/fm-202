/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-202's voice: one oscillator (pulse + saw + divided-down sub, all at once), a 24 dB/oct resonant low-pass that
 * oscillates by itself, one ADSR, one LFO with delay, accent, portamento. No noise source: the machine it is modelled
 * on has none. Ranges follow its published specifications. Integers only (docs/RULES.md).
 *
 * The oscillator and the filter run at 88.2 kHz (band-limited edges, then a half-band decimator), the envelope, the LFO
 * and the modulation every 16 frames, interpolated. Signals are Q24, in the filter Q27. Everything here runs in the audio ISR. */
#pragma once
#include "tl_tables.h"

enum { P_LRATE, P_LDELAY, P_VMOD, P_RANGE,      /* LFO / VCO */
       P_PW, P_PWSRC, P_TUNE, P_PORTA,          /* PULSE WIDTH, TUNE, PORTAMENTO */
       P_PULSE, P_SAW, P_SUB, P_SUBTYPE,        /* SOURCE MIXER */
       P_FREQ, P_RES, P_FENV, P_FMOD,           /* VCF */
       P_KYBD, P_VCA, P_ACC, P_ACCDST,          /* VCF KYBD, VCA, ACCENT */
       P_A, P_D, P_S, P_R, NPAR };
#define VCTL 16u                                /* frames per control step */
#define ONE (1 << 24)

typedef struct {
    /* the gate and the note (seq / keys, in the ISR) */
    uint32_t gate, note, acc, owner;
    int32_t tgt, pit;                           /* pitch, 1/4096 semitone: where to, now */
    uint32_t glide;
    /* oscillator */
    uint32_t ph, cnt, pw;
    int32_t hp, lp, ls, lb;                     /* AC coupling; the mixer's levels, smoothed (Q15) */
    /* filter: four stages, the ramped coefficients, the decimator's history */
    int32_t s[4], G, D, cut;
    int32_t h[16];
    uint32_t hi;
    /* envelope, LFO, amplifier */
    uint32_t stage;                             /* 0 release / idle, 1 attack, 2 decay + sustain */
    int32_t env, amp, gl, accv;
    uint32_t lph, lwait;
    int32_t drift, dtgt;
    uint32_t rnd, dcnt, hiss;
} vox_t;

static inline int32_t mq30(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 30); }
static inline int32_t mq15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }
static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the OTA's soft limit: x - 4/27 x^3, flat from +-1.5 (Q24 in, +-1.0 out); otaf: in Q27 */
static inline int32_t ota(int32_t x)
{
    int32_t y;
    if (x > ONE + ONE / 2) return ONE;
    if (x < -(ONE + ONE / 2)) return -ONE;
    y = (int32_t)(((int64_t)x * x) >> 24);
    y = (int32_t)(((int64_t)y * x) >> 24);
    return x - (int32_t)(((int64_t)y * 4854) >> 15);
}

static inline int32_t otaf(int32_t x)
{
    int32_t y;
    if (x > 3 << 26) return 1 << 27;
    if (x < -(3 << 26)) return -(1 << 27);
    y = (int32_t)(((int64_t)x * x) >> 27);
    y = (int32_t)(((int64_t)y * x) >> 27);
    return x - (int32_t)(((int64_t)y * 4854) >> 15);
}

/* a voice's note on: legato (the gate never fell) changes the pitch only; glide: portamento to it */
static void vox_on(vox_t *v, uint32_t note, uint32_t acc, uint32_t glide, uint32_t legato, uint32_t owner)
{
    v->note = note;
    v->tgt = (int32_t)note << 12;
    v->glide = glide;
    if (!glide) v->pit = v->tgt;
    v->acc = acc;
    v->owner = owner;
    if (!legato || !v->gate) { v->stage = 1; v->lwait = 0; }
    v->gate = 1;
}
static void vox_off(vox_t *v) { v->gate = 0; v->stage = 0; }

static uint32_t osc_inc(int32_t p)              /* 1/4096 semitone -> phase step at 88.2 kHz */
{
    int32_t oct = 0;
    uint32_t i, f, a;
    p = clampi(p, 0, 126 << 12);
    while (p < 120 << 12) { p += 12 << 12; oct++; }
    p -= 120 << 12;
    i = (uint32_t)p >> 8; f = (uint32_t)p & 255u;
    a = T_INC[i] + (((T_INC[i + 1u] - T_INC[i]) * f) >> 8);
    return a >> oct;
}

/* the sub oscillator's state from the count of the VCO's cycles: 1 oct square, 2 oct square, 2 oct 25 % pulse */
static inline int32_t sub_of(uint32_t cnt, uint32_t type)
{
    return type == 0u ? (cnt & 1u ? 1 : -1) : type == 1u ? (cnt & 2u ? 1 : -1) : (cnt & 3u) == 0u ? 1 : -1;
}

/* half-band decimator, 15 taps (zeros left out), Q15 */
#define HB0 16384
#define HB1 10350
#define HB3 (-2990)
#define HB5 1325
#define HB7 (-493)

/* VCTL frames: adds to mix[] (Q15 of the output's full scale). bend: 1/4096 semitone (pitch bend, vibrato) */
static void vox_render(vox_t *v, const volatile uint8_t *p, int32_t bend, int32_t *mix)
{
    int32_t lfo, depth, e, cut, G1, D1, dG, dD, a1, da, k, pit, mm;
    uint32_t inc, pw1, sh, inv, i, n, type = p[P_SUBTYPE], ld;

    /* ---- control: LFO (triangle), its delay: it waits, then fades in, both together up to 1 s */
    v->lph += T_LFO[p[P_LRATE] & 127u];
    lfo = (int32_t)(v->lph >> 16);              /* 0..65535 */
    lfo = lfo < 32768 ? lfo * 2 - 32768 : 98303 - lfo * 2;   /* +-32768 */
    ld = ((uint32_t)p[P_LDELAY] * 2756u) >> 8;  /* half the time, control steps */
    if (v->lwait < 100000u) v->lwait++;
    depth = v->lwait >= 2u * ld ? 32768 : v->lwait <= ld ? 0 : (int32_t)((v->lwait - ld) * 32768u / ld);
    lfo = (lfo * (depth >> 3)) >> 12;

    /* envelope */
    if (v->stage == 1u) {
        v->env += mq30(ONE + ONE / 2 - v->env, (int32_t)T_ATK[p[P_A] & 127u]);
        if (v->env >= ONE) { v->env = ONE; v->stage = 2; }
    } else if (v->stage == 2u)
        v->env += mq30((int32_t)p[P_S] * (ONE / 127) - v->env, (int32_t)T_DEC[p[P_D] & 127u]);
    else {
        v->env -= mq30(v->env, (int32_t)T_REL[p[P_R] & 127u]);
        if (v->env < 400) v->env = 0;
    }
    e = v->env;
    v->gl += ((v->gate ? ONE : 0) - v->gl) >> 2;   /* the GATE position: ~1 ms edges */
    if (!v->gate && v->gl < 400) v->gl = 0;
    k = v->acc ? (int32_t)p[P_ACC] * (ONE / 127) : 0;
    v->accv += (k - v->accv) >> 2;

    /* pitch: portamento, range, tune, LFO, a VCO's small drift (+-2 cents) */
    if (v->pit != v->tgt) {
        int32_t d = v->tgt - v->pit, st = mq30(d, (int32_t)T_POR[p[P_PORTA] & 127u]);
        v->pit = !v->glide || (d < 8 && d > -8) || !st ? v->tgt : v->pit + st;
    }
    if (++v->dcnt >= 256u) { v->dcnt = 0; v->rnd = v->rnd * 1664525u + 1013904223u; v->dtgt = (int32_t)(v->rnd >> 24) - 128; }
    v->drift += (v->dtgt * 64 - v->drift) >> 8;
    mm = p[P_VMOD];
    pit = v->pit + ((int32_t)p[P_RANGE] - 1) * (12 << 12) + ((int32_t)p[P_TUNE] - 64) * 64   /* +-1 semitone */
        + (((mm * mm * (lfo >> 4)) >> 9) * 3 >> 2) + (v->drift >> 7) + bend;                                /* LFO: up to an octave */
    inc = osc_inc(pit);

    /* pulse width: 50 % down to 5 %, by hand, by the LFO, by the envelope */
    {
        int32_t w = p[P_PW] * 258;              /* 0..32766 */
        if (p[P_PWSRC] == 0u) w = (w * ((lfo + 32768) >> 2)) >> 14;
        else if (p[P_PWSRC] == 2u) w = (w * (e >> 10)) >> 14;
        pw1 = 0x80000000u - (uint32_t)w * 58982u;   /* 0.5 - 0.45 w */
    }
    if (!v->pw) v->pw = pw1;

    /* cutoff in 1/4096 octave above 10 Hz: 11 octaves on the fader, +10 from the envelope, +-4 from the LFO, KYBD 0..100 % */
    cut = p[P_FREQ] * 355 + ((p[P_FENV] * (e >> 12)) * 10 >> 7)
        + ((p[P_FMOD] * (lfo >> 3)) * 4 >> 7)
        + ((((v->pit + bend - (60 << 12)) / 12) * p[P_KYBD]) / 127);
    if (p[P_ACCDST]) cut += (v->accv >> 12) * 5 / 2;
    v->cut += (cut - v->cut) >> 1;
    cut = clampi(v->cut, 0, 11 * 4096 - 1);
    i = (uint32_t)cut >> 7;
    G1 = (int32_t)(T_G[i] + (((T_G[i + 1u] - T_G[i]) >> 7) * ((uint32_t)cut & 127u)));
    k = p[P_RES] * 146;                         /* the loop's gain, Q12: 0..4.53; it sings from ~4 */
    {
        int32_t g2 = mq30(G1, G1), g4 = mq30(g2, g2);
        D1 = (int32_t)((1u << 29) / (uint32_t)(16384 + ((k * (g4 >> 16)) >> 12)));   /* 1 / (1 + k G^4), Q15 */
    }
    if (!v->D) { v->G = G1; v->D = D1; }

    /* amplifier: the envelope or the gate; an accent up to twice as loud */
    a1 = p[P_VCA] ? v->gl : e;
    a1 = (a1 >> 9) + (int32_t)(((int64_t)(a1 >> 9) * v->accv) >> 24);   /* Q15, 0..65535 */

    v->lp += (p[P_PULSE] * 90 - v->lp) >> 2;    /* Q15: 0.35 of full scale each */
    v->ls += (p[P_SAW] * 90 - v->ls) >> 2;
    v->lb += (p[P_SUB] * 90 - v->lb) >> 2;

    if (!a1 && !v->amp && k < 16000) {          /* silent: the phases go on, nothing is computed (a filter that sings by
                                                 * itself goes on singing behind the closed VCA, as the circuit does) */
        uint32_t o = v->ph, w = inc * VCTL * 2u;
        v->ph += w;
        if (v->ph < o) v->cnt++;
        v->G = G1; v->D = D1; v->pw = pw1;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
        for (i = 0; i < 16u; i++) v->h[i] = 0;
        return;
    }

    /* the band-limited edges' scale: 2^15 / inc, the shift that brings inc into 2^15..2^16 */
    for (sh = 0; (inc >> sh) >= 65536u; sh++) {}
    inv = (1u << 30) / (inc >> sh);            /* (inc is 2^18 at least: MIDI 0) */
    dG = (G1 - v->G) / 32; dD = (D1 - v->D) / 32; da = (a1 - v->amp) / (int32_t)VCTL;
    {
        uint32_t ph = v->ph, cnt = v->cnt, pw = v->pw, hiss = v->hiss;
        int32_t dpw = ((int32_t)(pw1 - pw)) / 32, G = v->G, D = v->D, amp = v->amp, hp = v->hp;
        int32_t s0 = v->s[0], s1 = v->s[1], s2 = v->s[2], s3 = v->s[3];
        int32_t sub = sub_of(cnt, type);
        for (n = 0; n < VCTL; n++) {
            uint32_t o;
            int32_t y = 0;
            for (o = 0; o < 2u; o++) {
                uint32_t np = ph + inc, q;
                int32_t saw, pul, sb, b, x, S;
                if (np < ph) { cnt++; sub = sub_of(cnt, type); }
                ph = np;
                pw += (uint32_t)dpw;
                saw = (int32_t)(ph >> 1) - 0x40000000;          /* Q30 */
                saw >>= 15;                                     /* +-32768 */
                pul = ph < pw ? 32768 : -32768;
                sb = sub * 32768;
                if (ph < inc) {                                 /* just after the wrap */
                    b = 32768 - (int32_t)(((ph >> sh) * inv) >> 15);
                    b = b > 0 ? (int32_t)(((uint32_t)b * (uint32_t)b) >> 15) : 0;
                    saw += b; pul -= b;
                    sb -= ((sub - sub_of(cnt - 1u, type)) >> 1) * b;
                } else if ((q = 0u - ph) <= inc) {              /* just before it */
                    b = 32768 - (int32_t)(((q >> sh) * inv) >> 15);
                    b = b > 0 ? (int32_t)(((uint32_t)b * (uint32_t)b) >> 15) : 0;
                    saw -= b; pul += b;
                    sb += ((sub_of(cnt + 1u, type) - sub) >> 1) * b;
                }
                q = ph - pw;
                if (q < inc) {                                  /* the pulse's falling edge */
                    b = 32768 - (int32_t)(((q >> sh) * inv) >> 15);
                    if (b > 0) pul += (int32_t)(((uint32_t)b * (uint32_t)b) >> 15);
                } else if ((q = pw - ph) <= inc) {
                    b = 32768 - (int32_t)(((q >> sh) * inv) >> 15);
                    if (b > 0) pul -= (int32_t)(((uint32_t)b * (uint32_t)b) >> 15);
                }
                x = ((saw * v->ls) >> 6) + ((pul * v->lp) >> 6) + ((sb * v->lb) >> 6);   /* Q24 */
                hp += (x - hp) >> 11;                           /* AC coupled, ~7 Hz */
                x -= hp;
                x = (x * 8) + (int32_t)(hiss >> 17) - 16384;   /* a circuit's own noise, -78 dB: it starts the self-oscillation */
                hiss = hiss * 1664525u + 1013904223u;
                /* the filter: zero-delay feedback around four one-pole stages, the input and the loop limited */
                G += dG; D += dD;
                S = mq30(mq30(mq30(s0, G) + s1, G) + s2, G) + s3;
                S -= mq30(S, G);
                x += mq15(x, k << 1) >> 1;                      /* (some of the bass the resonance takes comes back) */
                x -= (int32_t)(((int64_t)S * k) >> 12);
                x = otaf(mq15(x, D));
                b = mq30(x - s0, G); x = s0 + b; s0 = x + b;
                b = mq30(x - s1, G); x = s1 + b; s1 = x + b;
                b = mq30(x - s2, G); x = s2 + b; s2 = x + b;
                b = mq30(x - s3, G); x = s3 + b; s3 = x + b;
                v->h[v->hi & 15u] = x;                          /* (every second one passes the decimator below) */
                v->hi++;
                y = x;
            }
            (void)y;
            {
                const int32_t *h = v->h;
                uint32_t t = v->hi - 1u;
                int64_t a = (int64_t)h[(t - 7u) & 15u] * HB0;
                a += (int64_t)(h[(t - 6u) & 15u] + h[(t - 8u) & 15u]) * HB1;
                a += (int64_t)(h[(t - 4u) & 15u] + h[(t - 10u) & 15u]) * HB3;
                a += (int64_t)(h[(t - 2u) & 15u] + h[(t - 12u) & 15u]) * HB5;
                a += (int64_t)(h[t & 15u] + h[(t - 14u) & 15u]) * HB7;
                y = (int32_t)(a >> 27);                         /* Q15 */
            }
            amp += da;
            mix[n] += (int32_t)(((int64_t)y * amp) >> 15);
        }
        v->ph = ph; v->cnt = cnt; v->hiss = hiss; v->pw = pw1; v->G = G1; v->D = D1; v->amp = a1; v->hp = hp;
        v->s[0] = s0; v->s[1] = s1; v->s[2] = s2; v->s[3] = s3;
    }
}
