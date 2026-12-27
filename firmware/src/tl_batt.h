/* SPDX-License-Identifier: GPL-3.0-only */
/* The battery: the divider on ADC channel 3, slowly averaged. The stock firmware's steps are 531 / 561 / 591 (one, two,
 * three thirds, as Felucca and its family use them), so 501..591 is taken as empty..full. The FM-1 has no charger line:
 * only power from a computer can be told (a bolt); any charger makes the reading a little high. */
#pragma once
#define BATT_LO 501
#define BATT_HI 591
#define BATT_W 24                               /* the bar's pixels */

static int32_t batt_avg;                        /* raw * 16, 0: not read yet */
static int32_t batt_px = -1, batt_shown_raw;    /* the bar as it is on the screen */
static uint32_t batt_usb;

#ifdef DINGHY_HOST
#define BATT_READ() host_batt
#define BATT_USB() host_usb
#else
static int32_t batt_read(void)                  /* the converter is MASTER's too: the first reading after a change is thrown away */
{
    int32_t v;
    (void)fm1_adc_read(FM1_ADC_BATT);
    v = fm1_adc_read(FM1_ADC_BATT);
    (void)fm1_adc_read(FM1_ADC_MASTER);
    return v;
}
#define BATT_READ() batt_read()
#define BATT_USB() (usb.config && !usb.suspended ? 1u : 0u)
#endif

static int batt_poll(void)                      /* every pass; 1: the screen's battery is old */
{
    static uint32_t t, begun;
    int32_t v, px;
    uint32_t u = BATT_USB();
    int chg = u != batt_usb;
    batt_usb = u;
    if (begun && fm1_ms - t < 500u) return chg;
    begun = 1; t = fm1_ms;
    v = BATT_READ();
    if (v <= 0) return chg;
    batt_avg = batt_avg ? batt_avg + (v * 16 - batt_avg) / 8 : v * 16;
    v = batt_avg / 16;
    px = (v - BATT_LO) * BATT_W / (BATT_HI - BATT_LO);
    px = px < 0 ? 0 : px > BATT_W ? BATT_W : px;
    if (batt_px < 0 || (px != batt_px && (v - batt_shown_raw >= 3 || batt_shown_raw - v >= 3))) {   /* (no flicker between two pixels) */
        batt_px = px; batt_shown_raw = v; chg = 1;
    }
    return chg;
}
