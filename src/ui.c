/*
 * VioletRoom "Orchid Nitrous" UI
 * Rack-mount hardware aesthetic — 240x240 LCD
 *
 * Visual style: translucent-purple chassis, neon accents,
 * waveform scope, dimensional controls, glow indicators
 */
#include "ui.h"
#include "patches.h"

/* Platform drawing */
extern void clear(uint16_t color);
extern void rect(int x, int y, int w, int h, uint16_t color);
extern void line(int x1, int y1, int x2, int y2, uint16_t color);
extern void text(int x, int y, const char *s, uint16_t color);
extern void pixel(int x, int y, uint16_t color);

static const char *note_names[12] = {
    "C","C#","D","D#","E","F","F#","G","G#","A","A#","B"
};

/* ── Helpers ── */
static void int_to_str(int val, char *buf)
{
    if (val < 0) { *buf++ = '-'; val = -val; }
    char tmp[8]; int i = 0;
    if (val == 0) tmp[i++] = '0';
    else while (val > 0) { tmp[i++] = '0' + (val % 10); val /= 10; }
    while (i > 0) *buf++ = tmp[--i];
    *buf = '\0';
}
static void str_copy(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; }
static void str_cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }

/* ── Draw primitives ── */

/* Rounded-corner panel (simulated with corner pixels) */
static void draw_frame(int x, int y, int w, int h, uint16_t fill, uint16_t border)
{
    rect(x + 1, y, w - 2, h, fill);
    rect(x, y + 1, 1, h - 2, fill);
    rect(x + w - 1, y + 1, 1, h - 2, fill);
    /* border lines */
    line(x + 1, y, x + w - 2, y, border);
    line(x + 1, y + h - 1, x + w - 2, y + h - 1, border);
    line(x, y + 1, x, y + h - 2, border);
    line(x + w - 1, y + 1, x + w - 1, y + h - 2, border);
}

/* Horizontal bar meter */
static void draw_bar_h(int x, int y, int w, int h, int val, int max,
                        uint16_t fill, uint16_t bg)
{
    int fw = val * w / max;
    if (fw > w) fw = w;
    if (fw > 0) rect(x, y, fw, h, fill);
    if (fw < w) rect(x + fw, y, w - fw, h, bg);
}

/* Vertical bar meter */
static void draw_bar_v(int x, int y, int w, int h, int val, int max,
                        uint16_t fill, uint16_t bg)
{
    int fh = val * h / max;
    if (fh > h) fh = h;
    rect(x, y, w, h - fh, bg);
    if (fh > 0) rect(x, y + h - fh, w, fh, fill);
}

/* Page indicator strip */
static void draw_page_dots(int active)
{
    int total_w = NUM_PAGES * 6 + (NUM_PAGES - 1) * 4;
    int sx = (240 - total_w) / 2;
    for (int i = 0; i < NUM_PAGES; i++) {
        uint16_t col = (i == active) ? COL_DOT_ON : COL_DOT_OFF;
        int dx = sx + i * 10;
        rect(dx, 234, 6, 3, col);
    }
}

/* Title bar with rack-mount screws */
static void draw_title_bar(const char *title)
{
    rect(0, 0, 240, 22, COL_PANEL);
    line(0, 22, 240, 22, COL_BORDER);
    /* Rack screws (small circles) */
    rect(4, 7, 4, 4, COL_DIM);
    pixel(4, 7, COL_PANEL); pixel(7, 7, COL_PANEL);
    pixel(4, 10, COL_PANEL); pixel(7, 10, COL_PANEL);
    rect(232, 7, 4, 4, COL_DIM);
    pixel(232, 7, COL_PANEL); pixel(235, 7, COL_PANEL);
    pixel(232, 10, COL_PANEL); pixel(235, 10, COL_PANEL);
    text(14, 4, title, COL_ACCENT2);
}

/* ── Waveform display (pseudo-oscilloscope) ── */
static void draw_scope(ui_state_t *ui, int x, int y, int w, int h)
{
    draw_frame(x, y, w, h, COL_BG, COL_BORDER);
    /* Center line */
    int cy = y + h / 2;
    for (int i = x + 2; i < x + w - 2; i += 3)
        pixel(i, cy, COL_DIM);
    /* Quarter lines */
    for (int i = x + 2; i < x + w - 2; i += 6) {
        pixel(i, y + h / 4, COL_DOT_OFF);
        pixel(i, y + 3 * h / 4, COL_DOT_OFF);
    }
    /* Draw a waveform based on active notes */
    int any_note = 0;
    for (int i = 0; i < 128; i++) {
        if (ui->active_notes[i] > 0) { any_note = 1; break; }
    }
    if (any_note) {
        uint8_t fc = ui->frame_counter;
        int prev_y = cy;
        for (int px = x + 2; px < x + w - 2; px++) {
            /* Simple sine-ish wave animation */
            int phase = (px - x) * 8 + fc * 4;
            int amp = h / 3;
            /* Use a triangle wave approximation */
            int p = phase & 63;
            int v;
            if (p < 16) v = p * amp / 16;
            else if (p < 48) v = amp - (p - 16) * amp / 16;
            else v = -amp + (p - 48) * amp / 16;
            int py = cy - v;
            if (py < y + 2) py = y + 2;
            if (py > y + h - 3) py = y + h - 3;
            pixel(px, py, COL_WAVE);
            /* Glow below */
            if (py < cy) pixel(px, py + 1, COL_DOT_OFF);
            prev_y = py;
        }
    }
}

/* ── Page: Play (Orchid Nitrous main) ── */
static void draw_play(ui_state_t *ui, dx7_engine_t *eng, arp_t *arp)
{
    draw_title_bar("ORCHID NITROUS");

    /* Patch display — large central area */
    draw_frame(4, 26, 232, 44, COL_BG, COL_BORDER);
    char num_buf[8]; int_to_str(eng->current_patch + 1, num_buf);
    char title[40]; str_copy(title, num_buf);
    str_cat(title, " : "); str_cat(title, eng->voice.name);
    text(14, 34, title, COL_TEXT);
    /* Sub info */
    char info[32]; str_copy(info, "ALG ");
    char a[4]; int_to_str(eng->voice.algorithm + 1, a);
    str_cat(info, a); str_cat(info, "  FB ");
    char f[4]; int_to_str(eng->voice.feedback, f);
    str_cat(info, f); str_cat(info, "  6OP");
    text(14, 52, info, COL_DIM);

    /* Oscilloscope */
    draw_scope(ui, 4, 74, 232, 48);

    /* Operator level meters — 6 vertical bars */
    int bar_x = 10;
    int bar_w = 28;
    int bar_gap = 8;
    for (int i = 0; i < 6; i++) {
        int bx = bar_x + i * (bar_w + bar_gap);
        int by = 128;
        int bh = 44;
        draw_frame(bx, by, bar_w, bh, COL_BG, COL_BORDER);
        int lvl = (int)eng->voice.ops[i].ol;
        draw_bar_v(bx + 2, by + 2, bar_w - 4, bh - 4, lvl, 99, COL_BAR, COL_BG);
        /* Peak indicator */
        if (lvl > 80) {
            rect(bx + 2, by + 2, bar_w - 4, 2, COL_BAR_HI);
        }
        /* Label */
        char op[4]; str_copy(op, "O"); char n[4]; int_to_str(i + 1, n);
        str_cat(op, n);
        text(bx + 6, by + bh + 2, op, COL_DIM);
    }

    /* Mini keyboard — 2 octaves */
    int ky = 190; int kh = 24;
    for (int i = 0; i < 25; i++) {
        int note = 48 + i;
        int kx = 8 + i * 9;
        int pc = i % 12;
        int is_black = (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10);
        uint16_t col;
        if (ui->active_notes[note] > 0) col = COL_KEY_ON;
        else col = is_black ? COL_BG : COL_KEY_OFF;
        rect(kx, ky, 8, kh, col);
        line(kx, ky, kx, ky + kh, COL_BORDER);
    }

    /* Status bar */
    rect(0, 218, 240, 14, COL_PANEL);
    line(0, 218, 240, 218, COL_BORDER);
    if (ui->chord_enabled) text(8, 220, "CHD", COL_ACCENT);
    if (arp->enabled) {
        text(44, 220, "ARP", COL_ACCENT);
        char bpm[12]; int_to_str(15000 / arp->tempo_ms, bpm);
        str_cat(bpm, "BPM"); text(76, 220, bpm, COL_DIM);
    }
    text(170, 220, "MIDI", COL_DIM);
    /* VU dot */
    int any = 0;
    for (int i = 0; i < 128; i++) if (ui->active_notes[i]) { any = 1; break; }
    rect(220, 222, 8, 6, any ? COL_ACTIVE : COL_DOT_OFF);

    draw_page_dots(PAGE_PLAY);
}

/* ── Page: Patches ── */
static void draw_patches(ui_state_t *ui, dx7_engine_t *eng)
{
    draw_title_bar("PATCH BROWSER");

    uint8_t start = ui->scroll_offset;
    if (start > 24) start = 24;

    for (int i = 0; i < 8 && (start + i) < 32; i++) {
        int idx = start + i;
        int y = 26 + i * 24;
        uint16_t bg = (idx == ui->selected_patch) ? COL_PANEL2 : COL_BG;
        uint16_t fg = (idx == ui->selected_patch) ? COL_TEXT : COL_DIM;

        draw_frame(4, y, 232, 22, bg, COL_BORDER);

        char num[8]; int_to_str(idx + 1, num); str_cat(num, ".");
        text(12, y + 4, num, COL_DIM);
        text(42, y + 4, patch_names[idx], fg);

        if (idx == eng->current_patch) {
            rect(220, y + 6, 8, 8, COL_ACTIVE);
        }
    }

    /* Scroll indicator */
    int sh = 160 * 8 / 32;
    int sy = 26 + (192 - sh) * start / 24;
    rect(238, 26, 2, 192, COL_BG);
    rect(238, sy, 2, sh, COL_ACCENT);

    draw_page_dots(PAGE_PATCHES);
}

/* ── Page: Operator Detail ── */
static void draw_ops(ui_state_t *ui, dx7_engine_t *eng)
{
    draw_title_bar(eng->voice.name);

    char alg_str[20]; str_copy(alg_str, "ALGORITHM ");
    char an[4]; int_to_str(eng->voice.algorithm + 1, an);
    str_cat(alg_str, an);
    text(10, 28, alg_str, COL_TEXT);

    char fb_str[12]; str_copy(fb_str, "FEEDBACK ");
    char fn[4]; int_to_str(eng->voice.feedback, fn);
    str_cat(fb_str, fn);
    text(150, 28, fb_str, COL_DIM);

    for (int i = 0; i < 6; i++) {
        int y = 44 + i * 30;
        /* Op label */
        char op[8]; str_copy(op, "OP ");
        char on[4]; int_to_str(i + 1, on); str_cat(op, on);
        text(8, y + 2, op, COL_DIM);

        /* Level bar */
        int lvl = (int)eng->voice.ops[i].ol;
        draw_frame(40, y, 120, 14, COL_BG, COL_BORDER);
        draw_bar_h(42, y + 2, 116, 10, lvl, 99, COL_BAR, COL_BG);
        /* Peak glow */
        if (lvl > 85) {
            int pw = lvl * 116 / 99;
            rect(42 + pw - 3, y + 2, 3, 10, COL_BAR_HI);
        }

        /* Level number */
        char lv[4]; int_to_str(lvl, lv);
        text(168, y + 2, lv, COL_TEXT);

        /* Freq ratio or FIXED */
        if (eng->voice.ops[i].pm == 0) {
            char rb[8]; int_to_str(eng->voice.ops[i].pc, rb);
            str_cat(rb, "."); char ff[4]; int_to_str(eng->voice.ops[i].pf, ff);
            str_cat(rb, ff);
            text(200, y + 2, rb, COL_DIM);
        } else {
            text(200, y + 2, "FIX", COL_ACCENT);
        }

        /* Detune indicator dot */
        int dt = (int)eng->voice.ops[i].pd - 7;
        if (dt != 0) {
            uint16_t dc = (dt > 0) ? COL_ACCENT : COL_DIM;
            rect(192, y + 6, 4, 4, dc);
        }
    }

    draw_page_dots(PAGE_OPS);
}

/* ── Page: Chords ── */
static void draw_chords(ui_state_t *ui)
{
    draw_title_bar("CHORD ENGINE");

    /* On/off toggle */
    draw_frame(8, 30, 224, 24, COL_BG, COL_BORDER);
    text(16, 36, "CHORD MODE", COL_TEXT);
    text(160, 36, ui->chord_enabled ? "ON" : "OFF",
         ui->chord_enabled ? COL_ACTIVE : COL_DIM);

    /* Chord grid */
    text(8, 62, "TYPE", COL_DIM);
    for (int i = 0; i < NUM_CHORD_TYPES; i++) {
        int x = 12 + (i % 4) * 56;
        int y = 76 + (i / 4) * 26;
        uint16_t bg = (i == ui->chord_type) ? COL_PANEL2 : COL_BG;
        uint16_t fg = (i == ui->chord_type) ? COL_ACCENT : COL_TEXT;
        draw_frame(x, y, 50, 22, bg, COL_BORDER);
        text(x + 4, y + 4, chord_type_name(i), fg);
    }

    /* Inversion */
    draw_frame(8, 164, 224, 24, COL_BG, COL_BORDER);
    text(16, 170, "INVERSION", COL_DIM);
    char inv[4]; int_to_str(ui->chord_inversion, inv);
    text(160, 170, inv, COL_TEXT);

    /* Visual: chord intervals */
    int base = 60; /* Middle C */
    if (ui->chord_enabled) {
        text(8, 196, "NOTES:", COL_DIM);
        chord_t ch;
        chord_get(&ch, base, ui->chord_type, ui->chord_inversion);
        for (uint8_t n = 0; n < ch.count && n < 6; n++) {
            int nn = ch.notes[n] % 12;
            char nb[4]; str_copy(nb, note_names[nn]);
            text(60 + n * 28, 196, nb, COL_ACCENT);
        }
    }

    draw_page_dots(PAGE_CHORDS);
}

/* ── Page: Arp ── */
static void draw_arp(ui_state_t *ui, arp_t *arp)
{
    draw_title_bar("ARPEGGIATOR");

    /* On/off */
    draw_frame(8, 30, 224, 24, COL_BG, COL_BORDER);
    text(16, 36, "ARP MODE", COL_TEXT);
    text(160, 36, arp->enabled ? "ON" : "OFF",
         arp->enabled ? COL_ACTIVE : COL_DIM);

    /* Pattern selector */
    text(8, 62, "PATTERN", COL_DIM);
    for (int i = 0; i < ARP_NUM_MODES; i++) {
        int x = 12 + i * 56;
        uint16_t bg = (i == arp->mode) ? COL_PANEL2 : COL_BG;
        uint16_t fg = (i == arp->mode) ? COL_ACCENT : COL_TEXT;
        draw_frame(x, 76, 50, 22, bg, COL_BORDER);
        text(x + 4, 82, arp_mode_name(i), fg);
    }

    /* Tempo */
    draw_frame(8, 108, 224, 24, COL_BG, COL_BORDER);
    text(16, 114, "TEMPO", COL_DIM);
    uint16_t bpm = 15000 / arp->tempo_ms;
    char bpm_buf[16]; int_to_str(bpm, bpm_buf); str_cat(bpm_buf, " BPM");
    text(120, 114, bpm_buf, COL_TEXT);
    /* Tempo bar */
    draw_bar_h(16, 128, 208, 2, bpm, 300, COL_ACCENT, COL_DOT_OFF);

    /* Octaves */
    draw_frame(8, 140, 224, 24, COL_BG, COL_BORDER);
    text(16, 146, "OCTAVES", COL_DIM);
    for (int o = 1; o <= 4; o++) {
        uint16_t col = (o == arp->octaves) ? COL_ACCENT : COL_DIM;
        char os[4]; int_to_str(o, os);
        text(120 + (o - 1) * 24, 146, os, col);
    }

    /* Note count */
    draw_frame(8, 172, 224, 24, COL_BG, COL_BORDER);
    text(16, 178, "HELD NOTES", COL_DIM);
    char nc[4]; int_to_str(arp->count, nc);
    text(160, 178, nc, COL_TEXT);

    /* Step visualization */
    text(8, 204, "STEP", COL_DIM);
    for (int s = 0; s < 16; s++) {
        int sx = 10 + s * 14;
        uint16_t col;
        if (arp->enabled && s == (ui->frame_counter / 4) % 16)
            col = COL_ACTIVE;
        else if (s % 4 == 0)
            col = COL_PANEL2;
        else
            col = COL_DOT_OFF;
        rect(sx, 218, 10, 6, col);
    }

    draw_page_dots(PAGE_ARP);
}

/* ── Page: FX / Status ── */
static void draw_fx(ui_state_t *ui, dx7_engine_t *eng)
{
    draw_title_bar("SYSTEM STATUS");

    /* Firmware info */
    draw_frame(8, 30, 224, 36, COL_BG, COL_BORDER);
    text(16, 36, "VIOLET ROOM v3.0", COL_ACCENT2);
    text(16, 50, "ORCHID NITROUS EDITION", COL_DIM);

    /* Current patch */
    draw_frame(8, 72, 224, 24, COL_BG, COL_BORDER);
    text(16, 78, "PATCH", COL_DIM);
    text(80, 78, eng->voice.name, COL_TEXT);

    /* Engine stats */
    draw_frame(8, 102, 110, 24, COL_BG, COL_BORDER);
    text(16, 108, "VOICES", COL_DIM);
    text(80, 108, "8", COL_TEXT);

    draw_frame(122, 102, 110, 24, COL_BG, COL_BORDER);
    text(130, 108, "RATE", COL_DIM);
    text(180, 108, "48kHz", COL_TEXT);

    /* MIDI status */
    draw_frame(8, 132, 224, 24, COL_BG, COL_BORDER);
    text(16, 138, "MIDI", COL_DIM);
    text(60, 138, "USB", COL_TEXT);
    text(100, 138, "+", COL_DIM);
    text(116, 138, "TRS", COL_TEXT);

    /* Active notes count */
    int count = 0;
    for (int i = 0; i < 128; i++) if (ui->active_notes[i]) count++;
    draw_frame(8, 162, 224, 24, COL_BG, COL_BORDER);
    text(16, 168, "ACTIVE NOTES", COL_DIM);
    char cn[4]; int_to_str(count, cn);
    text(160, 168, cn, count > 0 ? COL_ACTIVE : COL_TEXT);

    /* Save hint */
    text(16, 200, "HOLD KNOB TO SAVE", COL_DIM);

    /* Identity */
    text(16, 218, "FM-1_86", COL_DIM);

    draw_page_dots(PAGE_FX);
}

/* ── Public API ── */

void ui_init(ui_state_t *ui)
{
    ui->page = PAGE_PLAY;
    ui->selected_patch = 0;
    ui->chord_type = 0;
    ui->chord_inversion = 0;
    ui->chord_enabled = 0;
    ui->scroll_offset = 0;
    ui->needs_redraw = 1;
    ui->last_redraw = 0;
    ui->vu_level = 0;
    ui->frame_counter = 0;
    for (int i = 0; i < 128; i++) ui->active_notes[i] = 0;
    for (int i = 0; i < 6; i++) ui->peak_levels[i] = 0;
}

void ui_draw(ui_state_t *ui, dx7_engine_t *eng, arp_t *arp)
{
    if (!ui->needs_redraw) return;
    ui->needs_redraw = 0;
    ui->frame_counter++;

    clear(COL_BG);

    switch (ui->page) {
    case PAGE_PLAY:    draw_play(ui, eng, arp); break;
    case PAGE_PATCHES: draw_patches(ui, eng); break;
    case PAGE_OPS:     draw_ops(ui, eng); break;
    case PAGE_CHORDS:  draw_chords(ui); break;
    case PAGE_ARP:     draw_arp(ui, arp); break;
    case PAGE_FX:      draw_fx(ui, eng); break;
    }
}

void ui_next_page(ui_state_t *ui)
{
    ui->page = (ui->page + 1) % NUM_PAGES;
    ui->needs_redraw = 1;
}

void ui_prev_page(ui_state_t *ui)
{
    ui->page = (ui->page == 0) ? NUM_PAGES - 1 : ui->page - 1;
    ui->needs_redraw = 1;
}

void ui_scroll(ui_state_t *ui, int8_t delta)
{
    switch (ui->page) {
    case PAGE_PATCHES:
        if (delta > 0 && ui->selected_patch < 31) {
            ui->selected_patch++;
            if (ui->selected_patch >= ui->scroll_offset + 8)
                ui->scroll_offset = ui->selected_patch - 7;
        } else if (delta < 0 && ui->selected_patch > 0) {
            ui->selected_patch--;
            if (ui->selected_patch < ui->scroll_offset)
                ui->scroll_offset = ui->selected_patch;
        }
        break;
    case PAGE_CHORDS:
        if (delta > 0)
            ui->chord_type = (ui->chord_type + 1) % NUM_CHORD_TYPES;
        else
            ui->chord_type = (ui->chord_type == 0) ? NUM_CHORD_TYPES - 1 : ui->chord_type - 1;
        break;
    case PAGE_ARP:
        break; /* tempo handled in main.c */
    }
    ui->needs_redraw = 1;
}

void ui_select(ui_state_t *ui, dx7_engine_t *eng)
{
    switch (ui->page) {
    case PAGE_PATCHES:
        dx7_load_patch(eng, ui->selected_patch, vmem_bank);
        break;
    case PAGE_CHORDS:
        ui->chord_enabled = !ui->chord_enabled;
        break;
    }
    ui->needs_redraw = 1;
}

void ui_note_on(ui_state_t *ui, uint8_t note, uint8_t vel)
{
    if (note < 128) {
        ui->active_notes[note] = vel;
        if (ui->page == PAGE_PLAY) ui->needs_redraw = 1;
    }
}

void ui_note_off(ui_state_t *ui, uint8_t note)
{
    if (note < 128) {
        ui->active_notes[note] = 0;
        if (ui->page == PAGE_PLAY) ui->needs_redraw = 1;
    }
}
