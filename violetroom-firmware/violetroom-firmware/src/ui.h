/*
 * VioletRoom UI — violet-themed 240x240 LCD interface
 */
#ifndef UI_H
#define UI_H

#include <stdint.h>
#include "dx7_engine.h"
#include "chords.h"
#include "arp.h"

/* UI pages */
#define PAGE_PLAY     0  /* Main performance page */
#define PAGE_PATCHES  1  /* Patch browser */
#define PAGE_CHORDS   2  /* Chord settings */
#define PAGE_ARP      3  /* Arpeggiator settings */
#define PAGE_DETAIL   4  /* Patch detail (operators) */
#define NUM_PAGES     5

/* Violet color palette (RGB565) */
#define COL_BG        0x1004  /* deep violet-black */
#define COL_PANEL     0x2008  /* dark violet panel */
#define COL_ACCENT    0x981F  /* bright violet */
#define COL_ACCENT2   0xC81F  /* lighter violet */
#define COL_TEXT      0xEF7D  /* soft white */
#define COL_DIM       0x8410  /* dimmed text */
#define COL_ACTIVE    0xF81F  /* magenta highlight */
#define COL_KEY_ON    0xA01F  /* key pressed */
#define COL_KEY_OFF   0x2008  /* key released */
#define COL_BAR       0x600F  /* level bar */

typedef struct {
    uint8_t  page;
    uint8_t  selected_patch;
    uint8_t  chord_type;
    uint8_t  chord_inversion;
    uint8_t  chord_enabled;
    uint8_t  scroll_offset;
    uint8_t  needs_redraw;
    uint8_t  active_notes[128]; /* velocity per note, 0=off */
    uint32_t last_redraw;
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
