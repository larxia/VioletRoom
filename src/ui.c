/*
 * VioletRoom UI — violet-themed LCD for the FM-1
 * Uses foma platform drawing API: clear, rect, line, text, pixel
 *
 * Screen: 240×240 pixels
 * Fonts: FONT_BIG (large text), default (small text)
 */
#include "ui.h"
#include "patches.h"

/* Platform drawing - declared in fm1.h */
extern void clear(uint16_t color);
extern void rect(int x, int y, int w, int h, uint16_t color);
extern void line(int x1, int y1, int x2, int y2, uint16_t color);
extern void text(int x, int y, const char *s, uint16_t color);
extern void pixel(int x, int y, uint16_t color);

/* Note names */
static const char *note_names[12] = {
    "C", "C#", "D", "D#", "E", "F",
    "F#", "G", "G#", "A", "A#", "B"
};

/* Integer-to-string helper (no sprintf on this platform) */
static void int_to_str(int val, char *buf)
{
    if (val < 0) {
        *buf++ = '-';
        val = -val;
    }
    char tmp[8];
    int i = 0;
    if (val == 0) {
        tmp[i++] = '0';
    } else {
        while (val > 0) {
            tmp[i++] = '0' + (val % 10);
            val /= 10;
        }
    }
    while (i > 0) {
        *buf++ = tmp[--i];
    }
    *buf = '\0';
}

/* String copy helper */
static void str_copy(char *dst, const char *src)
{
    while (*src) *dst++ = *src++;
    *dst = '\0';
}

/* String cat helper */
static void str_cat(char *dst, const char *src)
{
    while (*dst) dst++;
    while (*src) *dst++ = *src++;
    *dst = '\0';
}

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
    for (int i = 0; i < 128; i++) ui->active_notes[i] = 0;
}

/* ------------------------------------------------------------------ */
/* Draw: Main performance page                                         */
/* ------------------------------------------------------------------ */
static void draw_play(ui_state_t *ui, dx7_engine_t *eng, arp_t *arp)
{
    /* Title bar */
    rect(0, 0, 240, 28, COL_PANEL);
    text(8, 6, "VIOLET ROOM 2", COL_ACCENT2);

    /* Patch name — large and centered */
    rect(0, 32, 240, 48, COL_BG);
    char num_buf[8];
    int_to_str(eng->current_patch + 1, num_buf);
    char title[32];
    str_copy(title, num_buf);
    str_cat(title, ". ");
    str_cat(title, eng->voice.name);
    text(16, 40, title, COL_TEXT);

    /* Algorithm info */
    char alg_buf[16];
    str_copy(alg_buf, "ALG ");
    char a_num[4];
    int_to_str(eng->voice.algorithm + 1, a_num);
    str_cat(alg_buf, a_num);
    text(16, 68, alg_buf, COL_DIM);

    /* Feedback */
    char fb_buf[16];
    str_copy(fb_buf, "FB ");
    char f_num[4];
    int_to_str(eng->voice.feedback, f_num);
    str_cat(fb_buf, f_num);
    text(100, 68, fb_buf, COL_DIM);

    /* Mini keyboard visualization (notes 48-72, two octaves) */
    int key_y = 96;
    int key_h = 32;
    for (int i = 0; i < 25; i++) {
        int note = 48 + i;
        int x = 8 + i * 9;
        int is_black = 0;
        int pc = i % 12;
        if (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10)
            is_black = 1;

        uint16_t col;
        if (ui->active_notes[note] > 0) {
            col = COL_KEY_ON;
        } else {
            col = is_black ? COL_BG : COL_KEY_OFF;
        }
        rect(x, key_y, 8, key_h, col);
        /* Key border */
        line(x, key_y, x, key_y + key_h, COL_DIM);
    }

    /* Chord display */
    if (ui->chord_enabled) {
        text(16, 140, "CHORD", COL_ACCENT);
        text(80, 140, chord_type_name(ui->chord_type), COL_TEXT);
        char inv_buf[8];
        str_copy(inv_buf, "INV ");
        char i_num[4];
        int_to_str(ui->chord_inversion, i_num);
        str_cat(inv_buf, i_num);
        text(160, 140, inv_buf, COL_DIM);
    }

    /* Arp status */
    if (arp->enabled) {
        text(16, 160, "ARP", COL_ACCENT);
        text(60, 160, arp_mode_name(arp->mode), COL_TEXT);
        char bpm_buf[16];
        str_copy(bpm_buf, "");
        /* Approximate BPM from tempo_ms */
        uint16_t bpm = 15000 / arp->tempo_ms;
        char b_num[8];
        int_to_str(bpm, b_num);
        str_cat(bpm_buf, b_num);
        str_cat(bpm_buf, " BPM");
        text(130, 160, bpm_buf, COL_DIM);
    }

    /* Operator level meters */
    text(16, 188, "OP", COL_DIM);
    for (int i = 0; i < 6; i++) {
        int x = 50 + i * 30;
        int bar_h = (int)eng->voice.ops[i].ol * 40 / 99;
        rect(x, 230 - bar_h, 20, bar_h, COL_BAR);
        rect(x, 230, 20, 2, COL_ACCENT);
        char op_num[4];
        int_to_str(i + 1, op_num);
        text(x + 4, 188, op_num, COL_DIM);
    }

    /* Page indicator dots */
    for (int i = 0; i < NUM_PAGES; i++) {
        uint16_t col = (i == PAGE_PLAY) ? COL_ACCENT : COL_DIM;
        rect(104 + i * 8, 234, 4, 4, col);
    }
}

/* ------------------------------------------------------------------ */
/* Draw: Patch browser                                                 */
/* ------------------------------------------------------------------ */
static void draw_patches(ui_state_t *ui, dx7_engine_t *eng)
{
    rect(0, 0, 240, 28, COL_PANEL);
    text(8, 6, "PATCHES", COL_ACCENT2);

    /* List 8 patches at a time */
    uint8_t start = ui->scroll_offset;
    if (start > 24) start = 24;

    for (int i = 0; i < 8 && (start + i) < 32; i++) {
        int idx = start + i;
        int y = 36 + i * 24;
        uint16_t bg = (idx == ui->selected_patch) ? COL_ACCENT : COL_BG;
        uint16_t fg = (idx == ui->selected_patch) ? COL_BG : COL_TEXT;
        uint16_t fg2 = (idx == ui->selected_patch) ? COL_BG : COL_DIM;

        rect(4, y, 232, 22, bg);

        char num[8];
        int_to_str(idx + 1, num);
        str_cat(num, ".");
        text(12, y + 4, num, fg2);
        text(48, y + 4, patch_names[idx], fg);

        /* Current indicator */
        if (idx == eng->current_patch) {
            text(216, y + 4, ">", COL_ACTIVE);
        }
    }

    /* Page indicator dots */
    for (int i = 0; i < NUM_PAGES; i++) {
        uint16_t col = (i == PAGE_PATCHES) ? COL_ACCENT : COL_DIM;
        rect(104 + i * 8, 234, 4, 4, col);
    }
}

/* ------------------------------------------------------------------ */
/* Draw: Chord settings                                                */
/* ------------------------------------------------------------------ */
static void draw_chords(ui_state_t *ui)
{
    rect(0, 0, 240, 28, COL_PANEL);
    text(8, 6, "CHORDS", COL_ACCENT2);

    /* Enabled toggle */
    text(16, 44, "CHORD MODE", COL_TEXT);
    text(160, 44, ui->chord_enabled ? "ON" : "OFF",
         ui->chord_enabled ? COL_ACCENT : COL_DIM);

    /* Chord type selector */
    text(16, 76, "TYPE", COL_DIM);
    for (int i = 0; i < NUM_CHORD_TYPES; i++) {
        int x = 16 + (i % 4) * 56;
        int y = 96 + (i / 4) * 24;
        uint16_t col = (i == ui->chord_type) ? COL_ACCENT : COL_TEXT;
        text(x, y, chord_type_name(i), col);
    }

    /* Inversion */
    text(16, 180, "INVERSION", COL_DIM);
    char inv[4];
    int_to_str(ui->chord_inversion, inv);
    text(140, 180, inv, COL_TEXT);

    /* Page indicator dots */
    for (int i = 0; i < NUM_PAGES; i++) {
        uint16_t col = (i == PAGE_CHORDS) ? COL_ACCENT : COL_DIM;
        rect(104 + i * 8, 234, 4, 4, col);
    }
}

/* ------------------------------------------------------------------ */
/* Draw: Arp settings                                                  */
/* ------------------------------------------------------------------ */
static void draw_arp(ui_state_t *ui, arp_t *arp)
{
    rect(0, 0, 240, 28, COL_PANEL);
    text(8, 6, "ARPEGGIATOR", COL_ACCENT2);

    /* Enabled */
    text(16, 44, "ARP MODE", COL_TEXT);
    text(160, 44, arp->enabled ? "ON" : "OFF",
         arp->enabled ? COL_ACCENT : COL_DIM);

    /* Mode */
    text(16, 76, "PATTERN", COL_DIM);
    for (int i = 0; i < ARP_NUM_MODES; i++) {
        uint16_t col = (i == arp->mode) ? COL_ACCENT : COL_TEXT;
        text(16 + i * 56, 96, arp_mode_name(i), col);
    }

    /* Tempo */
    text(16, 128, "TEMPO", COL_DIM);
    uint16_t bpm = 15000 / arp->tempo_ms;
    char bpm_buf[16];
    int_to_str(bpm, bpm_buf);
    str_cat(bpm_buf, " BPM");
    text(100, 128, bpm_buf, COL_TEXT);

    /* Octaves */
    text(16, 160, "OCTAVES", COL_DIM);
    char oct[4];
    int_to_str(arp->octaves, oct);
    text(100, 160, oct, COL_TEXT);

    /* Notes in arp */
    text(16, 192, "NOTES", COL_DIM);
    char n_buf[4];
    int_to_str(arp->count, n_buf);
    text(100, 192, n_buf, COL_TEXT);

    /* Page indicator dots */
    for (int i = 0; i < NUM_PAGES; i++) {
        uint16_t col = (i == PAGE_ARP) ? COL_ACCENT : COL_DIM;
        rect(104 + i * 8, 234, 4, 4, col);
    }
}

/* ------------------------------------------------------------------ */
/* Draw: Patch detail (operator view)                                  */
/* ------------------------------------------------------------------ */
static void draw_detail(ui_state_t *ui, dx7_engine_t *eng)
{
    rect(0, 0, 240, 28, COL_PANEL);
    text(8, 6, eng->voice.name, COL_ACCENT2);

    char alg_buf[16];
    str_copy(alg_buf, "ALGORITHM ");
    char a_num[4];
    int_to_str(eng->voice.algorithm + 1, a_num);
    str_cat(alg_buf, a_num);
    text(16, 36, alg_buf, COL_TEXT);

    /* Operator details */
    for (int i = 0; i < 6; i++) {
        int y = 60 + i * 28;
        char op_buf[8];
        str_copy(op_buf, "OP");
        char o_num[4];
        int_to_str(i + 1, o_num);
        str_cat(op_buf, o_num);
        text(8, y, op_buf, COL_DIM);

        /* Level bar */
        int bar_w = (int)eng->voice.ops[i].ol * 100 / 99;
        rect(50, y + 2, bar_w, 10, COL_BAR);
        rect(50 + bar_w, y + 2, 100 - bar_w, 10, COL_PANEL);

        /* Level number */
        char lv[4];
        int_to_str(eng->voice.ops[i].ol, lv);
        text(160, y, lv, COL_TEXT);

        /* Ratio/fixed */
        if (eng->voice.ops[i].pm == 0) {
            char r_buf[8];
            int_to_str(eng->voice.ops[i].pc, r_buf);
            str_cat(r_buf, ".");
            char f_str[4];
            int_to_str(eng->voice.ops[i].pf, f_str);
            str_cat(r_buf, f_str);
            text(190, y, r_buf, COL_DIM);
        } else {
            text(190, y, "FIX", COL_DIM);
        }
    }

    /* Page indicator dots */
    for (int i = 0; i < NUM_PAGES; i++) {
        uint16_t col = (i == PAGE_DETAIL) ? COL_ACCENT : COL_DIM;
        rect(104 + i * 8, 234, 4, 4, col);
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void ui_draw(ui_state_t *ui, dx7_engine_t *eng, arp_t *arp)
{
    if (!ui->needs_redraw) return;
    ui->needs_redraw = 0;

    clear(COL_BG);

    switch (ui->page) {
    case PAGE_PLAY:    draw_play(ui, eng, arp); break;
    case PAGE_PATCHES: draw_patches(ui, eng); break;
    case PAGE_CHORDS:  draw_chords(ui); break;
    case PAGE_ARP:     draw_arp(ui, arp); break;
    case PAGE_DETAIL:  draw_detail(ui, eng); break;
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
        if (delta > 0) {
            ui->chord_type = (ui->chord_type + 1) % NUM_CHORD_TYPES;
        } else {
            ui->chord_type = (ui->chord_type == 0) ? NUM_CHORD_TYPES - 1 : ui->chord_type - 1;
        }
        break;
    case PAGE_ARP:
        /* Scroll adjusts tempo */
        {
            uint16_t bpm = 15000 / ui->last_redraw; /* unused, just adjust */
            int16_t new_ms = (int16_t)delta * -5;
            /* handled in main.c via encoder */
        }
        break;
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
