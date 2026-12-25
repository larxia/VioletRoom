/*
 * VioletRoom "Orchid Nitrous" UI — 240x240 LCD
 * Rack-mount hardware-inspired aesthetic
 */
#ifndef UI_H
#define UI_H

#include <stdint.h>
#include "dx7_engine.h"
#include "chords.h"
#include "arp.h"

/* UI pages */
#define PAGE_PLAY     0  /* Main performance — waveform + patch */
#define PAGE_PATCHES  1  /* Patch browser */
#define PAGE_OPS      2  /* Operator detail — 6 bar meters */
#define PAGE_CHORDS   3  /* Chord settings */
#define PAGE_ARP      4  /* Arpeggiator */
#define PAGE_FX       5  /* Effects / status */
#define NUM_PAGES     6

/* ── Orchid Nitrous palette (RGB565) ── */
#define COL_BG        0x1004  /* near-black violet */
#define COL_PANEL     0x2008  /* dark panel strip */
#define COL_PANEL2    0x280A  /* lighter panel accent */
#define COL_ACCENT    0x981F  /* violet neon */
#define COL_ACCENT2   0xC81F  /* hot magenta */
#define COL_GLOW      0xA81F  /* mid glow */
#define COL_TEXT      0xEF7D  /* soft white */
#define COL_DIM       0x6B4D  /* dimmed lavender */
#define COL_ACTIVE    0xF81F  /* bright magenta */
#define COL_KEY_ON    0xA01F  /* key pressed */
#define COL_KEY_OFF   0x2008  /* key released */
#define COL_BAR       0x600F  /* operator bar */
#define COL_BAR_HI    0x901F  /* bar peak */
#define COL_BORDER    0x3810  /* subtle frame */
#define COL_DOT_ON    0xC81F  /* page dot active */
#define COL_DOT_OFF   0x2808  /* page dot inactive */
#define COL_WAVE      0x7C1F  /* waveform line */

typedef struct {
    uint8_t  page;
    uint8_t  selected_patch;
    uint8_t  chord_type;
    uint8_t  chord_inversion;
    uint8_t  chord_enabled;
    uint8_t  scroll_offset;
    uint8_t  needs_redraw;
    uint8_t  active_notes[128];
    uint32_t last_redraw;
    /* Orchid Nitrous extras */
    uint8_t  peak_levels[6];     /* operator peak hold */
    uint8_t  vu_level;           /* master VU */
    uint8_t  frame_counter;      /* animation tick */
} ui_state_t;

void ui_init(ui_state_t *ui);
void ui_draw(ui_state_t *ui, dx7_engine_t *eng, arp_t *arp);
void ui_next_page(ui_state_t *ui);
void ui_prev_page(ui_state_t *ui);
void ui_scroll(ui_state_t *ui, int8_t delta);
void ui_select(ui_state_t *ui, dx7_engine_t *eng);
void ui_note_on(ui_state_t *ui, uint8_t note, uint8_t vel);
void ui_note_off(ui_state_t *ui, uint8_t note);

#endif /* UI_H */
