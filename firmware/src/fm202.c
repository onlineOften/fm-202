/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-202: a two-line micro composer and mono synth for the M-VAVE FM-1, after the class of 1983. Built on Dinghy
 * (zvenson), on the platform of Felucca (Leo Kuroshita, Huegelton Instruments) as SLOOP (isod89) carries it.
 *
 *   tl_voice.h    the voice           tl_seq.h    the two-channel sequencer
 *   tl_patches.h  factory sounds      this file   the panel, the screen, MIDI, storage
 *
 * MANUAL.md says what every key does. The chip: integers only, no 64-bit division (docs/RULES.md). */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define APP_NAME "FM-202"
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#define CV_MAX (240u * 124u)
#include "platform.c"
#ifndef RING_PUBLISH
#define RING_PUBLISH() ((void)0)                 /* (the host) */
#endif
#include "tl_voice.h"
#include "tl_seq.h"
#include "tl_patches.h"

/* ---- what survives a power-off */
#define SET_VER 1u
static struct {
    uint8_t ver, ch, sync_int, click, ch2out, grid, cycle, preset;   /* ch2out: 0 inside, 1 MIDI, 2 both */
    int8_t oct, transpose;
    uint16_t tempo;
    uint8_t tape, pad[3];
    patch_t patch;                              /* the panel as it was left */
} set;
static volatile uint8_t par[NPAR];              /* the panel now: the main loop writes, the ISR reads */

/* ---- the ISR: events in, both lines, out */
static vox_t vox[2];
#define EVN 64u
static volatile uint32_t ev[EVN], ev_w, ev_r;   /* the keys' notes, for the ISR: note | flags << 8 | voice << 16 */
#define EV_ON 1u
#define EV_ACC 2u
#define EV_GLIDE 4u
#define EV_LEGATO 8u
#define EV_PANIC 16u
static volatile uint32_t oq[EVN], oq_w, oq_r;   /* MIDI to send, for the main loop: status | d1 << 8 | d2 << 16 */
static volatile uint32_t click_on, lfo_lamp, dsp_load;   /* dsp_load: percent, the MIDI page shows it */
static volatile uint32_t snd_note[2];           /* what each voice plays, 0 = its gate is down (the key LEDs) */
static uint32_t click_left, click_ph, click_inc, was_run, vib_ph;

static void ev_put(uint32_t voice, uint32_t note, uint32_t fl)
{
    if (ev_w - ev_r >= EVN) return;
    ev[ev_w % EVN] = note | fl << 8 | voice << 16;
    RING_PUBLISH();
    ev_w++;
}
static void oq_put(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (oq_w - oq_r >= EVN) return;
    oq[oq_w % EVN] = st | d1 << 8 | d2 << 16;
    RING_PUBLISH();
    oq_w++;
}

static int32_t sine(uint32_t ph)                /* a cycle over 2^32 -> +-32767 (Dinghy's parabola) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

static void app_tick(uint32_t tick);             /* 24 a quarter, in the ISR */
#define CLOCK_TICK(tick, ofs) ((void)(ofs), app_tick(tick))
#define CLK_BPM_MAX 300u
#include "kit_clock.h"

static void app_tick(uint32_t tick)
{
    uint32_t lead = seq_rec ? 96u : 0u;         /* a bar of count-in */
    if (!clk_ext()) { if (!tick) oq_put(0xFAu, 0, 0); oq_put(0xF8u, 0, 0); }
    if (tick % 24u == 0u && (click_on || seq_rec)) {
        click_left = 265; click_ph = 0;
        click_inc = tick % 96u ? 155826907u : 233740360u;
    }
    if (tick < lead) { if (!tick) seq_rewind(); return; }
    if (seq_tick(tick - lead)) clk_req = 2;     /* CYCLE off, both lines are through */
}

static void play(uint32_t note, uint32_t vel);
static void stop(uint32_t note);
static void all_off(void);
static void cc_in(uint32_t n, uint32_t v);
static void preset_load(uint32_t n);
#define MIDI_NOTE(on, note, vel) ((on) ? play(note, vel) : stop(note))
#define MIDI_CC(n, v) cc_in(n, v)
#define MIDI_PROGRAM(n) preset_load(n)
#define MIDI_PANIC() all_off()
#include "kit_midi.h"

static void seq_note(uint32_t ch, uint32_t on, uint32_t note, uint32_t fl, uint32_t legato)   /* tl_seq.h, in the ISR */
{
    uint32_t mch = (midi_out_ch() + ch) & 15u;
    if (!ch || set.ch2out != 1u) {
        if (on) vox_on(&vox[ch], note, fl & STEP_ACC, fl & STEP_POR, legato, 1);
        else if (vox[ch].owner == 1u) vox_off(&vox[ch]);
    }
    if (ch && !set.ch2out) return;
    if (on && legato == note + 1u) return;      /* a tie */
    oq_put((on ? 0x90u : 0x80u) | mch, note, on ? (fl & STEP_ACC ? 127u : 90u) : 0u);
    if (on && legato) oq_put(0x80u | mch, legato - 1u, 0);
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t f, i, c;
    int32_t bend = bend_q12(), vol = midi_vol_q15();
#ifndef DINGHY_HOST
    uint32_t t0 = fm1_ticks();
#endif
    for (f = 0; f < n; f += VCTL) {
        int32_t mix[VCTL] = {0}, b;
        clk_block(f);                           /* the transport, 16 frames at a time: a step lands within 0.4 ms */
        clk_frames += CLK_CTL;
        if (clk_run != was_run) {
            was_run = clk_run;
            if (!clk_run) { seq_off(0); seq_off(1); }
            if (!clk_run && !clk_ext()) oq_put(0xFCu, 0, 0);
        }
        while (ev_r != ev_w) {
            uint32_t e = ev[ev_r % EVN], fl = e >> 8 & 255u;
            vox_t *v = &vox[e >> 16 & 1u];
            ev_r++;
            if (fl & EV_PANIC) { vox_off(&vox[0]); vox_off(&vox[1]); }
            else if (fl & EV_ON) vox_on(v, e & 127u, fl & EV_ACC, fl & EV_GLIDE, fl & EV_LEGATO, 0);
            else if (!v->owner) vox_off(v);
        }
        vib_ph += 8570500u;                     /* the mod wheel: 5.5 Hz, +-1/2 semitone */
        b = bend + ((sine(vib_ph) * (int32_t)midi_mod) >> 11);
        vox_render(&vox[0], par, b, mix);
        vox_render(&vox[1], par, b, mix);
        for (i = 0; i < VCTL; i++) {
            int32_t s = clampi(mix[i], -200000, 200000);
            s = ota(s * 512) >> 9;               /* both lines and an accent bend softly into full scale */
            s = (s * vol) >> 15;
            if (click_left) { click_ph += click_inc; s += sine(click_ph) * (int32_t)click_left / 1060; click_left--; }
            out[2u * (f + i)] += s;
            out[2u * (f + i) + 1u] += s;
        }
    }
    for (c = 0; c < 2u; c++) snd_note[c] = vox[c].gate ? vox[c].note : 0u;
    lfo_lamp = vox[set.ch & 1u].lph >> 31;
#ifndef DINGHY_HOST
    t0 = (fm1_ticks() - t0) / FM1_TICKS_PER_US; /* the share of the block's 5805 us this took, the worst lately */
    t0 = t0 * 100u / 5805u;
    if (t0 >= dsp_load) dsp_load = t0;
#endif
}

/* ---- the keys, monophonic: the last note counts, a held one comes back (main loop) */
static uint8_t held[16];
static uint32_t nheld, edited, edit_t;          /* edited: something to save */

static void touch(void) { edited = 1; edit_t = fm1_ms; }

static uint32_t rec_now(void)                   /* ticks since the count-in ended (0 in its last moment) */
{
    uint32_t t = clk_tick ? clk_tick - 1u : 0u;
    return t >= 96u ? t - 96u : t + rec.grid / 2u + 1u >= 96u ? 0u : 0xFFFFFFFFu;
}
static int recording(void) { return seq_rec && clk_run && rec.state; }

static void live_drop(uint32_t note)
{
    uint32_t i, k;
    for (i = k = 0; i < nheld; i++) if (held[i] != note) held[k++] = held[i];
    nheld = k;
}
static void play(uint32_t note, uint32_t vel)
{
    uint32_t leg;
    if (note > 127u || !note || !vel) return;
    live_drop(note);
    leg = nheld != 0u;
    if (nheld < 16u) held[nheld++] = (uint8_t)note;
    ev_put(set.ch, note, EV_ON | (vel >= 112u ? EV_ACC : 0u) | (leg ? EV_LEGATO | (par[P_PORTA] ? EV_GLIDE : 0u) : 0u));
    if (recording()) { uint32_t t = rec_now(); if (t != 0xFFFFFFFFu) rec_hit(t, note); }
}
static void stop(uint32_t note)
{
    uint32_t top = nheld ? held[nheld - 1u] : 0u;
    if (!top) return;
    live_drop(note);
    if (note != top) return;
    if (nheld) ev_put(set.ch, held[nheld - 1u], EV_ON | EV_LEGATO | (par[P_PORTA] ? EV_GLIDE : 0u));
    else ev_put(set.ch, 0, 0);
    if (recording()) { uint32_t t = rec_now(); if (t != 0xFFFFFFFFu) rec_release(t); }
}
static void all_off(void) { nheld = 0; ev_put(0, 0, EV_PANIC); }
static int quiet(void)
{
    uint32_t c;
    for (c = 0; c < 2u; c++) if (vox[c].gate || vox[c].amp) return 0;
    return !clk_run && ev_r == ev_w;
}

#include "kit_mirror.h"
#define BACKUP_TAG0 'T'
#define BACKUP_TAG1 'L'
#define BACKUP_STOP() (all_off(), clock_stop())
#include "kit_backup.h"

/* ---- sounds and tapes */
static patch_t user[NFACT];                     /* U01..U32, blob 0 */
#define TAPE_VER 0x31304C54u                    /* "TL01" */
typedef struct {
    uint32_t ver;
    uint16_t len[2], tempo;
    uint8_t cycle, oct;
    int8_t transpose;
    uint8_t pad[3];
    patch_t patch;
    step_t step[SEQ_MAX];
} tape_t;
static tape_t tape __attribute__((section(".pool")));
_Static_assert(sizeof(tape_t) <= SLOT_MAX && sizeof(patch_t) == 32u, "a tape fits a slot");

static const uint8_t PMAX[NPAR] = {127, 127, 127, 3, 127, 2, 127, 127, 127, 127, 127, 2,
                                   127, 127, 127, 127, 127, 1, 127, 1, 127, 127, 127, 127};
static char cur_name[9];
static uint32_t panel_dirty = 1;                /* the values on the screen are old */

static void panel_set(const patch_t *p)
{
    uint32_t i;
    for (i = 0; i < NPAR; i++) par[i] = p->p[i] > PMAX[i] ? PMAX[i] : p->p[i];
    for (i = 0; i < 8u; i++) cur_name[i] = p->name[i];
    cur_name[8] = 0;
    panel_dirty = 1;
}
static void panel_get(patch_t *p)
{
    uint32_t i;
    for (i = 0; i < NPAR; i++) p->p[i] = par[i];
    for (i = 0; i < 8u; i++) p->name[i] = 0;
    for (i = 0; i < 8u && cur_name[i]; i++) p->name[i] = cur_name[i];
}
static void preset_load(uint32_t n)
{
    n %= NFACT * 2u;
    set.preset = (uint8_t)n;
    panel_set(n < NFACT ? &FACT[n] : &user[n - NFACT]);
    touch();
}
static int tape_save(uint32_t i)
{
    uint32_t k;
    tape.ver = TAPE_VER;
    tape.len[0] = (uint16_t)seq_len[0]; tape.len[1] = (uint16_t)seq_len[1];
    tape.tempo = set.tempo; tape.cycle = set.cycle; tape.transpose = set.transpose; tape.oct = 0;
    tape.pad[0] = tape.pad[1] = tape.pad[2] = 0;
    panel_get(&tape.patch);
    for (k = 0; k < SEQ_MAX; k++) tape.step[k] = seq_mem[k];
    return slot_save(i, &tape, sizeof tape);
}
static void set_apply(void);
static int tape_load(uint32_t i)
{
    uint32_t k;
    if (slot_load(i, &tape, sizeof tape) || tape.ver != TAPE_VER || (uint32_t)tape.len[0] + tape.len[1] > SEQ_MAX) return -1;
    fm1_irq_off();
    seq_len[0] = seq_len[1] = 0;
    fm1_irq_on();
    for (k = 0; k < SEQ_MAX; k++) seq_mem[k] = tape.step[k];
    seq_len[0] = tape.len[0]; seq_len[1] = tape.len[1];
    set.tempo = tape.tempo; set.cycle = tape.cycle; set.transpose = tape.transpose;
    panel_set(&tape.patch);
    set_apply();
    return 0;
}

static void demo(void)                          /* what plays before there is a tape: two bars, two lines */
{
    static const step_t A[] = {
        {33, 6, 4, 1}, {33, 6, 3, 0}, {45, 6, 6, 0}, {36, 6, 3, 2}, {0, 6, 0, 0}, {33, 6, 3, 0}, {40, 6, 6, 1}, {43, 6, 4, 2},
        {33, 6, 4, 0}, {0, 6, 0, 0}, {33, 6, 3, 1}, {45, 6, 3, 0}, {31, 6, 6, 0}, {33, 6, 3, 2}, {38, 6, 3, 0}, {40, 6, 3, 1},
        {33, 6, 4, 1}, {33, 6, 3, 0}, {45, 6, 6, 0}, {36, 6, 3, 2}, {0, 6, 0, 0}, {33, 6, 3, 0}, {40, 6, 6, 1}, {43, 6, 4, 2},
        {29, 6, 4, 1}, {29, 6, 3, 0}, {41, 6, 6, 0}, {33, 6, 3, 2}, {31, 12, 8, 1}, {43, 6, 6, 0}, {47, 6, 3, 2}};
    static const step_t B[] = {{69, 18, 10, 0}, {72, 18, 10, 0}, {71, 12, 12, 0}, {67, 48, 40, 2},
                               {0, 12, 0, 0}, {64, 12, 6, 0}, {67, 24, 24, 0}, {69, 48, 36, 2}};
    uint32_t i;
    for (i = 0; i < sizeof A / sizeof A[0]; i++) seq_insert(0, seq_len[0], A[i]);
    for (i = 0; i < sizeof B / sizeof B[0]; i++) seq_insert(1, seq_len[1], B[i]);
}

static void set_apply(void)
{
    if (set.ch > 1u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 300u) set.tempo = 120;
    if (set.ch2out > 2u) set.ch2out = 0;
    if (set.grid > 3u) set.grid = 0;
    if (set.oct < -3 || set.oct > 3) set.oct = 0;
    if (set.transpose < -12 || set.transpose > 12) set.transpose = 0;
    if (set.tape > 7u) set.tape = 0;
    if (set.pad[0] > 16u) set.pad[0] = 0;       /* pad[0]: the MIDI channel */
    set.preset %= NFACT * 2u; set.cycle &= 1u; set.click &= 1u; set.sync_int &= 1u;
    clk_tempo = set.tempo; seq_cycle = set.cycle; seq_transpose = set.transpose; click_on = set.click;
    midi_ch = set.pad[0];
    if (clk_sync_int != set.sync_int) clock_set_sync(set.sync_int);
}

static void cc_in(uint32_t n, uint32_t v)       /* the usual numbers, and the panel in order from CC 20 (24 of them) */
{
    static const uint8_t MAP[][2] = {{5, P_PORTA}, {70, P_S}, {71, P_RES}, {72, P_R}, {73, P_A}, {74, P_FREQ}, {75, P_D}, {76, P_LRATE},
                                     {78, P_LDELAY}, {79, P_FENV}};
    uint32_t i, p = NPAR;
    for (i = 0; i < sizeof MAP / sizeof MAP[0]; i++) if (MAP[i][0] == n) p = MAP[i][1];
    if (p == NPAR && n >= 20u && n < 20u + NPAR) p = n - 20u;
    if (p == NPAR) return;
    par[p] = (uint8_t)(PMAX[p] == 127u ? v : v * (PMAX[p] + 1u) >> 7);
    panel_dirty = 1;
    touch();
}

#include "tl_name.h"
#include "tl_batt.h"
#include "tl_screen.h"

/* ---- MIDI, also while the screen draws */
static uint32_t idle_ok;
static void midi_out(void)
{
    while (oq_r != oq_w) {
        uint32_t m = oq[oq_r % EVN];
        oq_r++;
        midi_send(m & 255u, m >> 8 & 127u, m >> 16 & 127u);
    }
}
static void app_idle(void) { if (idle_ok) { midi_poll(1); midi_out(); } }

/* a knob: slow turns step by one, fast ones run */
static int32_t knob(uint32_t e, int32_t v, int32_t lo, int32_t hi, uint32_t fast, uint32_t *chg)
{
    static uint32_t t_last[8];
    int32_t d = fm1_enc_take(e);
    uint32_t dt = fm1_ms - t_last[e & 7u];
    if (!d) return v;
    t_last[e & 7u] = fm1_ms;
    if (fast) { if (dt < 25u) d *= 5; else if (dt < 60u) d *= 3; }
    *chg = 1;
    return clampi(v + d, lo, hi);
}

#ifdef DINGHY_HOST
static void dump(void)                          /* (the tests: the sound now, the names as flash has them) */
{
    static patch_t f[NFACT];
    uint32_t i;
    printf("dump now=%c%02u [%s] page=%u batt=%d usb=%u tempo=%u\n", set.preset < NFACT ? 'F' : 'U', (unsigned)(set.preset % NFACT + 1u), cur_name,
           (unsigned)page, (int)batt_px, (unsigned)batt_usb, (unsigned)set.tempo);
    if (!blob_load(0, f, sizeof f)) for (i = 0; i < NFACT; i++) {
        uint32_t k, h = 0;
        for (k = 0; k < NPAR; k++) h = h * 31u + f[i].p[k];
        printf("dump U%02u [%.8s] %08x\n", (unsigned)(i + 1u), f[i].name, (unsigned)h);
    }
}
#endif

static void app_main(void)
{
    static const uint8_t GRID[4] = {6, 4, 3, 1};
    static const uint8_t TIMES[] = {1, 2, 3, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 72, 96, 144, 192};   /* STEP TIMEs */
    uint32_t t_start, home_t = 0, home_dn = 0, prev = 0, k, panel = 3, arm = 0, del_t = 0, i;
    uint8_t key[27] = {0};
    step_t nw = {0, 24, 12, 0};                 /* a new step: a quarter, half of it sounding */
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        uint8_t *z = (uint8_t *)&set;
        for (k = 0; k < sizeof set; k++) z[k] = 0;
        set.ver = SET_VER; set.tempo = 120; set.cycle = 1; set.patch = FACT[0];
    }
    if (blob_load(0, user, sizeof user)) for (k = 0; k < NFACT; k++) user[k] = FACT[NFACT - 1u];
    vox[0].rnd = 1; vox[1].rnd = 77777;
    {
        patch_t p = set.patch;                  /* (a tape brings its own sound: the panel as it was left counts more) */
        if (tape_load(set.tape)) demo();
        panel_set(&p);
    }
    set_apply();
    page = panel;
#ifdef DINGHY_HOST
    host_dump = dump;
#endif
    t_start = fm1_ms;

    for (;;) {
        uint32_t keys, down, up, rel, b, chg = 0, base, c = set.ch;
        if (mirror_poll()) scr_all();
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        clock_poll();
        midi_out();

        /* the keys */
        base = (uint32_t)(53 + 12 * set.oct);
        keys = fm1_in.notes; down = keys & ~prev; up = prev & ~keys; prev = keys;
        for (k = 0; k < 27u; k++) {
            if (down >> k & 1u && page == PG_NAME && !qr_on) {   /* typing a name: no sound */
                key[k] = 0xFF;
                nm_type(k);
            } else if (down >> k & 1u) {
                key[k] = (uint8_t)(base + k);
                key_note(1, key[k], 100);
                if (page == PG_SEQ && arm && !clk_run) {   /* writing: the pitch goes into this step, on to the next */
                    if (cursor < seq_len[c]) seq_at(c, cursor)->pitch = key[k];
                    else { nw.pitch = key[k]; nw.fl = 0; if (seq_insert(c, cursor, nw)) say("MEMORY FULL"); }
                    if (cursor < seq_len[c]) cursor++;
                    scr_seq = 1;
                }
            }
            if (up >> k & 1u && key[k] != 0xFF) key_note(0, key[k], 0);
        }

        /* the buttons */
        b = fm1_input_edges(&rel);
        if (qr_on && b) { qr_on = 0; page_new = 1; b = 0; home_dn = 0; }   /* any button closes the QR code, and only that */
        if (b & (1u << BTN_HOME)) { home_dn = 1; home_t = fm1_ms; }
        if (!(fm1_in.buttons & (1u << BTN_HOME))) home_dn = 0;
        if (home_dn && fm1_ms - home_t >= 5000u) { home_dn = 0; splash = 0; qr_on = 1; page_new = 1; }
        if (page == PG_NAME) {                  /* naming: the buttons are its own (PLAY plays) */
            if (b & (1u << BTN_OCT_DOWN)) nm_move(-1);
            if (b & (1u << BTN_OCT_UP)) nm_move(1);
            if (b & (1u << BTN_FX)) nm_del();
            if (b & (1u << BTN_SEL)) { nm.set = (uint8_t)((nm.set + 1u) % 3u); nm_draw = 1; }
            if (b & (1u << BTN_HOME)) page = PG_SAVE;
            else if (b & (1u << BTN_SAVE)) { nm_trim(); clock_stop(); all_off(); want = W_NAME; page = PG_SAVE; }
            b &= 1u << BTN_PLAY;
            if (page != PG_NAME) b = 0;
        } else if (page == PG_SAVE && b & (1u << BTN_EDIT)) {
            if (!want) { nm_open(save_to, user[save_to].name); page = PG_NAME; }
            b = 0;
        }
        if (b & (1u << BTN_OCT_DOWN) && set.oct > -3) { set.oct--; chg = 1; }
        if (b & (1u << BTN_OCT_UP) && set.oct < 3) { set.oct++; chg = 1; }
        if (b & (1u << BTN_ARP)) {              /* CHANNEL */
            all_off();
            set.ch ^= 1u; c = set.ch; chg = 1; scr_head = scr_seq = 1;
            if (cursor > seq_len[c]) cursor = seq_len[c];
        }
        if (b & (1u << BTN_HOME)) page = panel;
        if (b & (1u << BTN_SEQ)) page = page == PG_SEQ ? panel : PG_SEQ;
        if (b & (1u << BTN_GLO)) page = page == PG_GLO1 ? PG_GLO2 : PG_GLO1;
        if ((page == PG_GLO1 || page == PG_GLO2) && b & (1u << BTN_SEL)) {   /* TAP: before SEL can mean the mixer */
            clock_tap();
            set.tempo = (uint16_t)clk_tempo;
            chg = 1; panel_dirty = 1;
            b &= ~(1u << BTN_SEL);
        }
        if (page == PG_SEQ && !(b & (1u << BTN_SEQ))) {
            step_t *s = cursor < seq_len[c] ? seq_at(c, cursor) : 0;
            if (b & (1u << BTN_SEL)) { step_t n = s ? *s : nw; if (!n.pitch) n.pitch = 60; if (seq_insert(c, cursor, n)) say("MEMORY FULL"); }   /* INS */
            if (b & (1u << BTN_FX)) { if (s) seq_delete(c, cursor); else if (cursor) seq_delete(c, --cursor); del_t = fm1_ms; }                  /* DEL */
            if (b & (1u << BTN_ENV) && s) s->fl ^= STEP_ACC;
            if (b & (1u << BTN_LFO) && s) s->fl ^= STEP_POR;
            if (b & (1u << BTN_EDIT)) {
                if (recording()) { uint32_t t = rec_now(); if (t != 0xFFFFFFFFu) rec_hit(t, 0); }                                              /* TAP */
                else {                          /* REST */
                    if (s) s->pitch = 0;
                    else { step_t r = nw; r.pitch = 0; r.fl = 0; if (seq_insert(c, cursor, r)) say("MEMORY FULL"); }
                    if (cursor < seq_len[c]) cursor++;
                }
            }
            if (rel & (1u << BTN_EDIT) && recording() && rec.tap) { uint32_t t = rec_now(); if (t != 0xFFFFFFFFu) rec_release(t); }
            if (b & (1u << BTN_FX | 1u << BTN_ENV | 1u << BTN_LFO | 1u << BTN_EDIT | 1u << BTN_SEL)) scr_seq = 1;
        } else if (!(b & (1u << BTN_SEQ))) {
            if (b & (1u << BTN_LFO)) page = panel = page == 0u ? 1u : 0u;
            if (b & (1u << BTN_SEL)) page = panel = 2;
            if (b & (1u << BTN_FX)) page = panel = 3;
            if (b & (1u << BTN_EDIT)) page = panel = 4;
            if (b & (1u << BTN_ENV)) page = panel = 5;
        }
        if (fm1_in.buttons & (1u << BTN_FX) && del_t && page == PG_SEQ && fm1_ms - del_t > 1200u) {   /* DEL held: the line is cleared */
            del_t = 0;
            seq_len[c] = 0; cursor = 0; scr_seq = 1;
            say(c ? "CH2 CLEARED" : "CH1 CLEARED");
        }
        if (!(fm1_in.buttons & (1u << BTN_FX))) del_t = 0;
        if (page == PG_SAVE && want) {          /* waiting for the sound to end: one thing at a time */
            b &= ~(1u << BTN_SAVE | 1u << BTN_REC | 1u << BTN_PLAY);
        } else if (page == PG_SAVE) {
            if (b & (1u << BTN_SAVE)) {         /* the sound */
                clock_stop(); all_off(); want = W_SOUND;
            }
            if (b & (1u << BTN_REC)) { clock_stop(); all_off(); want = W_TAPE; }
            if (b & (1u << BTN_PLAY)) { clock_stop(); all_off(); want = W_LOAD; }
            b &= ~(1u << BTN_REC | 1u << BTN_PLAY);
        } else if (b & (1u << BTN_SAVE)) {
            page = PG_SAVE;
            if (set.preset >= NFACT && !want) save_to = set.preset - NFACT;   /* a user sound: its own slot is meant */
        }
        if (b & (1u << BTN_REC)) {
            if (recording() || (clk_run && seq_rec)) clock_stop();
            else if (!clk_run) arm ^= 1u;
            scr_lcd = 1;
        }
        if (b & (1u << BTN_PLAY)) {
            if (!clk_run && arm) { rec_begin(c, GRID[set.grid]); seq_rec = c + 1u; page = PG_SEQ; cursor = 0; }
            clock_toggle();
        }
        if (seq_rec && !clk_run && !clk_req) {  /* the recording ends */
            rec_end(0);
            seq_rec = 0; arm = 0; cursor = 0; scr_seq = 1; scr_lcd = 1;
        }

        /* the knobs */
        if (page < 6u) {
            uint32_t ch2 = 0;
            for (i = 0; i < 4u; i++) {
                uint32_t p = page * 4u + i, x = 0;
                int32_t v = knob(ENC_KNOB1 + i, par[p], 0, PMAX[p], PMAX[p] == 127u, &x);
                if (x) { par[p] = (uint8_t)v; panel_dirty = 1; chg = 1; }
            }
            i = (uint32_t)knob(ENC_SELECT, (int32_t)page, 0, 5, 0, &ch2);
            if (ch2) page = panel = i;
        } else if (page == PG_SEQ) {
            uint32_t mv = 0, x = 0;
            step_t s = cursor < seq_len[c] ? *seq_at(c, cursor) : nw;
            cursor = (uint32_t)knob(ENC_SELECT, (int32_t)cursor, 0, (int32_t)seq_len[c], 0, &mv);
            if (!mv) {
                int32_t d;
                s.pitch = (uint8_t)knob(ENC_KNOB1, s.pitch ? s.pitch : 60, 1, 127, 0, &x);
                if ((d = fm1_enc_take(ENC_KNOB2)) != 0) {   /* STEP TIME through the note values; the gate keeps its share */
                    uint32_t old = s.step, leg = s.gate == s.step;
                    for (; d > 0; d--) { for (i = 0; i < sizeof TIMES && TIMES[i] <= s.step; i++) {} if (i < sizeof TIMES) s.step = TIMES[i]; }
                    for (; d < 0; d++) { for (i = sizeof TIMES; i > 1u && TIMES[i - 1u] >= s.step; i--) {} s.step = i > 1u || TIMES[0] < s.step ? TIMES[i - 1u] : 1u; }
                    s.gate = leg ? s.step : (uint8_t)(((uint32_t)s.gate * s.step + old / 2u) / old);
                    if (!s.gate) s.gate = 1;
                    x |= 2u;
                }
                { uint32_t y = 0; s.step = (uint8_t)knob(ENC_ALGORITHM, s.step, 1, 192, 0, &y); if (s.gate > s.step) s.gate = s.step; x |= y << 1; }
                { uint32_t y = 0; s.gate = (uint8_t)knob(ENC_KNOB3, s.gate, 1, s.step, 0, &y); x |= y << 1; }
                { uint32_t y = 0; s.fl = (uint8_t)knob(ENC_KNOB4, s.fl & 3u, 0, 3, 0, &y); x |= y; }
                if (x & 2u) { nw.step = s.step; nw.gate = s.gate; }   /* the next new step takes these times */
                if (x) { if (cursor < seq_len[c]) { if (!(x & 1u)) s.pitch = seq_at(c, cursor)->pitch; seq_put(c, cursor, s); } scr_seq = 1; }
            } else scr_seq = 1;
        } else if (page == PG_GLO1) {
            uint32_t x = 0;
            set.tempo = (uint16_t)knob(ENC_KNOB1, set.tempo, 40, 300, 1, &x);
            set.sync_int = (uint8_t)knob(ENC_KNOB2, set.sync_int, 0, 1, 0, &x);
            set.cycle = (uint8_t)knob(ENC_KNOB3, set.cycle, 0, 1, 0, &x);
            set.transpose = (int8_t)knob(ENC_KNOB4, set.transpose, -12, 12, 0, &x);
            if (x) { chg = 1; panel_dirty = 1; }
        } else if (page == PG_GLO2) {
            uint32_t x = 0;
            set.pad[0] = (uint8_t)knob(ENC_KNOB1, set.pad[0], 0, 16, 0, &x);
            set.ch2out = (uint8_t)knob(ENC_KNOB2, set.ch2out, 0, 2, 0, &x);
            set.grid = (uint8_t)knob(ENC_KNOB3, set.grid, 0, 3, 0, &x);
            set.click = (uint8_t)knob(ENC_KNOB4, set.click, 0, 1, 0, &x);
            if (x) { chg = 1; panel_dirty = 1; all_off(); }
        } else if (page == PG_NAME) {
            int32_t d;
            if ((d = fm1_enc_take(ENC_SELECT)) != 0) nm_move(d);
            if ((d = fm1_enc_take(ENC_KNOB1)) != 0) nm_turn(d);
        } else if (!want) {
            uint32_t x = 0;
            save_to = (uint32_t)knob(ENC_KNOB1, (int32_t)save_to, 0, (int32_t)NFACT - 1, 0, &x);
            tape_to = (uint32_t)knob(ENC_KNOB2, (int32_t)tape_to, 0, (int32_t)NSLOT - 1, 0, &x);
            if (x) panel_dirty = 1;
        }
        if (page > PG_SEQ) {                    /* knobs that do nothing here: what they turned must not come out on the next page */
            fm1_enc_take(ENC_SELECT);
            if (page >= PG_SAVE) for (i = ENC_KNOB2; i <= ENC_KNOB4; i++) fm1_enc_take(i);
            if (page == PG_NAME) { fm1_enc_take(ENC_ALGORITHM); fm1_enc_take(ENC_PRESETS); }
        }
        if (page != PG_SEQ && page != PG_NAME) {   /* ALGORITHM is always the cutoff */
            uint32_t x = 0;
            int32_t v = knob(ENC_ALGORITHM, par[P_FREQ], 0, 127, 1, &x);
            if (x) { par[P_FREQ] = (uint8_t)v; panel_dirty = 1; chg = 1; }
        }
        if (page != PG_NAME) {
            uint32_t x = 0;
            int32_t v = knob(ENC_PRESETS, set.preset, 0, (int32_t)NFACT * 2 - 1, 0, &x);
            if (x) { preset_load((uint32_t)v); scr_head = 1; }
        }
        if (chg) { set_apply(); touch(); }

        if (want && quiet()) {                  /* flash is written only when nothing sounds */
            if (want == W_SOUND) {
                panel_get(&user[save_to]);
                k = (uint32_t)blob_save(0, user, sizeof user);
                if (!k) { set.preset = (uint8_t)(NFACT + save_to); scr_head = 1; touch(); }
                panel_dirty = 1;
                say(k ? "SAVE FAILED" : "SOUND SAVED");
            } else if (want == W_NAME) {        /* the slot's name only; its sound stays */
                patch_t *u = &user[nm.slot], old = *u;
                for (i = 0; i < NAME_N; i++) u->name[i] = nm.s[i];
                k = (uint32_t)blob_save(0, user, sizeof user);
                if (k) *u = old;
                else if (set.preset == NFACT + nm.slot) {   /* it is the sound that plays */
                    for (i = 0; i < NAME_N; i++) cur_name[i] = nm.s[i];
                    cur_name[NAME_N] = 0;
                    scr_head = 1;
                    touch();
                }
                panel_dirty = 1;
                say(k ? "SAVE FAILED" : "NAME SAVED");
            } else if (want == W_TAPE) {
                k = (uint32_t)tape_save(tape_to);
                if (!k) { set.tape = (uint8_t)tape_to; touch(); }
                say(k ? "SAVE FAILED" : "TAPE SAVED");
            } else {
                k = (uint32_t)tape_load(tape_to);
                if (!k) { set.tape = (uint8_t)tape_to; cursor = 0; touch(); }
                say(k ? "TAPE IS EMPTY" : "TAPE LOADED");
                scr_head = 1;
            }
            want = 0;
        }

        midi_poll(0);
        if (batt_poll()) scr_head = 1;

        /* the lights */
        {
            uint32_t lit = 0, run = clk_run;
            static uint32_t beat_seen, beat_t;
            for (k = 0; k < 2u; k++)
                if (snd_note[k] >= base && snd_note[k] < base + 27u) lit |= 1u << (snd_note[k] - base);
            for (k = 0; k < 27u; k++) fm1_led_key(KEY_LED(k), lit >> k & 1u);
            if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
            fm1_led_key(BTN_PLAY, run && fm1_ms - beat_t > 90u);
            fm1_led_key(BTN_REC, arm || seq_rec);
            fm1_led_key(BTN_ARP, set.ch);
            fm1_led_key(BTN_OCT_DOWN, set.oct < 0);
            fm1_led_key(BTN_OCT_UP, set.oct > 0);
            fm1_led_key(BTN_SEQ, page == PG_SEQ);
            fm1_led_key(BTN_GLO, page == PG_GLO1 || page == PG_GLO2);
            fm1_led_key(BTN_SAVE, page >= PG_SAVE);
            fm1_led_key(BTN_LFO, page == PG_SEQ ? cursor < seq_len[c] && seq_at(c, cursor)->fl & STEP_POR : page < 2u || lfo_lamp);
            fm1_led_key(BTN_SEL, page == 2u);
            fm1_led_key(BTN_FX, page == 3u);
            fm1_led_key(BTN_EDIT, page == 4u);
            fm1_led_key(BTN_ENV, page == PG_SEQ ? cursor < seq_len[c] && seq_at(c, cursor)->fl & STEP_ACC : page == 5u);
        }

        if (splash && (b || down || chg || page != panel || clk_run || fm1_ms - t_start > 2500u)) {   /* the start is over */
            splash = 0;
            page_new = 1;
        }

        idle_ok = 1;
        scr_draw(arm);
        idle_ok = 0;

        if (edited && quiet() && fm1_ms - edit_t > 2000u) {
            panel_get(&set.patch);
            settings_save(&set, sizeof set);
            edited = 0;
        }
    }
}
