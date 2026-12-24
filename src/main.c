/*
 * VioletRoom — Custom DX7 Firmware for M-VAVE FM-1
 *
 * A violet-themed 6-operator FM synthesizer with:
 * - 32 original VioletRoom patches embedded
 * - Chord engine (12 chord types, inversions)
 * - Arpeggiator (Up, Down, Up/Down, Random)
 * - 8-voice polyphony
 * - MIDI in (USB + TRS)
 *
 * Built on the foma platform (patrickchristianandrews/foma)
 * Entry points: setup(), loop(), audio()
 */

#include "fm1.h"
#include "dx7_engine.h"
#include "chords.h"
#include "arp.h"
#include "ui.h"
#include "patches.h"

/* ------------------------------------------------------------------ */
/* Global state (shared between loop and audio via volatile)            */
/* ------------------------------------------------------------------ */
static dx7_engine_t  engine;
static arp_t         arpeggio;
static ui_state_t    ui;

/* MIDI note events queued from loop() for audio() */
#define EVENT_QUEUE_SIZE 32
typedef struct {
    uint8_t type;    /* 0=none, 1=note_on, 2=note_off, 3=all_off */
    uint8_t note;
    uint8_t vel;
} midi_event_t;

static volatile midi_event_t event_queue[EVENT_QUEUE_SIZE];
static volatile uint8_t eq_head = 0;
static volatile uint8_t eq_tail = 0;

static void push_event(uint8_t type, uint8_t note, uint8_t vel)
{
    uint8_t next = (eq_head + 1) % EVENT_QUEUE_SIZE;
    if (next == eq_tail) return; /* full, drop */
    event_queue[eq_head].type = type;
    event_queue[eq_head].note = note;
    event_queue[eq_head].vel  = vel;
    eq_head = next;
}

/* Settings saved to flash */
typedef struct {
    uint8_t patch;
    uint8_t chord_type;
    uint8_t chord_inv;
    uint8_t chord_on;
    uint8_t arp_mode;
    uint8_t arp_tempo_hi;
    uint8_t arp_tempo_lo;
    uint8_t arp_octaves;
    uint8_t pad[8]; /* future use */
} vr_settings_t;

static vr_settings_t saved;

/* Previous arp note for note-off */
static uint8_t arp_prev_note = 0;
static uint8_t arp_prev_active = 0;

/* ------------------------------------------------------------------ */
/* setup() — called once at power-on                                   */
/* ------------------------------------------------------------------ */
void setup(void)
{
    /* Init engine */
    dx7_init(&engine);
    arp_init(&arpeggio);
    ui_init(&ui);

    /* Load saved settings or defaults */
    if (settings_load(&saved, sizeof(saved))) {
        ui.selected_patch = saved.patch;
        ui.chord_type = saved.chord_type;
        ui.chord_inversion = saved.chord_inv;
        ui.chord_enabled = saved.chord_on;
        arpeggio.mode = saved.arp_mode;
        arpeggio.tempo_ms = ((uint16_t)saved.arp_tempo_hi << 8) | saved.arp_tempo_lo;
        arpeggio.octaves = saved.arp_octaves;
        if (arpeggio.tempo_ms < 50) arpeggio.tempo_ms = 150;
        if (arpeggio.octaves < 1 || arpeggio.octaves > 4) arpeggio.octaves = 1;
    }

    /* Load initial patch */
    dx7_load_patch(&engine, ui.selected_patch, vmem_bank);

    /* Request full redraw */
    ui.needs_redraw = 1;
}

/* ------------------------------------------------------------------ */
/* Handle MIDI input                                                   */
/* ------------------------------------------------------------------ */
static void handle_midi(void)
{
    uint8_t msg[4];
    while (midi_read(msg, MIDI_USB) || midi_read(msg, MIDI_TRS)) {
        uint8_t status = msg[0] & 0xF0;
        /* uint8_t chan = msg[0] & 0x0F; */

        switch (status) {
        case 0x90: /* Note On */
            if (msg[2] > 0) {
                uint8_t note = msg[1];
                uint8_t vel = msg[2];

                ui_note_on(&ui, note, vel);

                if (ui.chord_enabled) {
                    /* Play chord */
                    chord_t ch;
                    chord_get(&ch, note, ui.chord_type, ui.chord_inversion);
                    for (uint8_t i = 0; i < ch.count; i++) {
                        push_event(1, ch.notes[i], vel);
                    }
                } else if (arpeggio.enabled) {
                    /* Add to arp */
                    arp_add_note(&arpeggio, note);
                } else {
                    /* Direct play */
                    push_event(1, note, vel);
                }
            } else {
                /* Note On with vel 0 = Note Off */
                goto note_off;
            }
            break;

        case 0x80: /* Note Off */
        note_off:
            {
                uint8_t note = msg[1];
                ui_note_off(&ui, note);

                if (ui.chord_enabled) {
                    chord_t ch;
                    chord_get(&ch, note, ui.chord_type, ui.chord_inversion);
                    for (uint8_t i = 0; i < ch.count; i++) {
                        push_event(2, ch.notes[i], 0);
                    }
                } else if (arpeggio.enabled) {
                    arp_remove_note(&arpeggio, note);
                    if (arpeggio.count == 0) {
                        push_event(3, 0, 0); /* all notes off */
                    }
                } else {
                    push_event(2, note, 0);
                }
            }
            break;

        case 0xB0: /* Control Change */
            if (msg[1] == 1) {
                /* Mod wheel — could modulate LFO depth */
            } else if (msg[1] == 123) {
                /* All Notes Off */
                push_event(3, 0, 0);
                arp_clear(&arpeggio);
            }
            break;

        case 0xE0: /* Pitch Bend */
            /* Future: pitch bend support */
            break;
        }
    }
}

/* ------------------------------------------------------------------ */
/* Handle panel (buttons, knobs, keys)                                 */
/* ------------------------------------------------------------------ */
static void handle_panel(void)
{
    /* Physical keys → MIDI notes */
    for (int k = 0; k < 25; k++) {
        int key = KEY_FIRST_NOTE + k;
        if (key_pressed(key)) {
            uint8_t note = 48 + k; /* C3 to C5 */
            uint8_t vel = 100;

            ui_note_on(&ui, note, vel);

            if (ui.chord_enabled) {
                chord_t ch;
                chord_get(&ch, note, ui.chord_type, ui.chord_inversion);
                for (uint8_t i = 0; i < ch.count; i++) {
                    push_event(1, ch.notes[i], vel);
                }
            } else if (arpeggio.enabled) {
                arp_add_note(&arpeggio, note);
            } else {
                push_event(1, note, vel);
            }
        }
        /* Note: key release handling would use key_released if available,
         * or track state. For now keys are momentary via the platform. */
    }

    /* Play button: toggle arp */
    if (key_pressed(BTN_PLAY)) {
        arpeggio.enabled = !arpeggio.enabled;
        if (!arpeggio.enabled) {
            arp_clear(&arpeggio);
            push_event(3, 0, 0);
        }
        ui.needs_redraw = 1;
    }

    /* Encoder 1 (left knob): scroll / adjust per page */
    int8_t enc1 = encoder(ENC_KNOB1);
    if (enc1 != 0) {
        switch (ui.page) {
        case PAGE_PLAY:
            /* Knob changes patch directly */
            {
                int8_t p = (int8_t)engine.current_patch + enc1;
                if (p < 0) p = 31;
                if (p > 31) p = 0;
                dx7_load_patch(&engine, (uint8_t)p, vmem_bank);
                ui.selected_patch = (uint8_t)p;
            }
            break;
        case PAGE_PATCHES:
            ui_scroll(&ui, enc1);
            break;
        case PAGE_CHORDS:
            ui_scroll(&ui, enc1); /* scroll chord type */
            break;
        case PAGE_ARP:
            /* Adjust tempo */
            {
                int16_t ms = (int16_t)arpeggio.tempo_ms - enc1 * 5;
                if (ms < 50) ms = 50;
                if (ms > 500) ms = 500;
                arpeggio.tempo_ms = (uint16_t)ms;
            }
            break;
        case PAGE_DETAIL:
            /* Scroll through ops — future */
            break;
        }
        ui.needs_redraw = 1;
    }

    /* Encoder 2 (right knob): page navigation */
    int8_t enc2 = encoder(ENC_KNOB2);
    if (enc2 > 0) ui_next_page(&ui);
    if (enc2 < 0) ui_prev_page(&ui);

    /* Encoder push (if available): select / confirm */
    if (key_pressed(ENC_KNOB1)) {
        ui_select(&ui, &engine);
    }

    /* Long-hold encoder: save settings */
    if (key_held(ENC_KNOB1)) {
        saved.patch = engine.current_patch;
        saved.chord_type = ui.chord_type;
        saved.chord_inv = ui.chord_inversion;
        saved.chord_on = ui.chord_enabled;
        saved.arp_mode = arpeggio.mode;
        saved.arp_tempo_hi = (uint8_t)(arpeggio.tempo_ms >> 8);
        saved.arp_tempo_lo = (uint8_t)(arpeggio.tempo_ms & 0xFF);
        saved.arp_octaves = arpeggio.octaves;
        settings_save(&saved, sizeof(saved));
        /* Brief visual feedback would go here */
    }
}

/* ------------------------------------------------------------------ */
/* loop() — called repeatedly: read inputs, update state, draw         */
/* ------------------------------------------------------------------ */
void loop(void)
{
    handle_midi();
    handle_panel();

    /* Arpeggiator tick */
    if (arpeggio.enabled && arpeggio.count > 0) {
        uint8_t note, vel;
        uint8_t ev = arp_tick(&arpeggio, millis(), &note, &vel);
        if (ev == 1) {
            /* Note off previous arp note */
            if (arp_prev_active) {
                push_event(2, arp_prev_note, 0);
            }
            /* Note on new */
            push_event(1, note, vel);
            arp_prev_note = note;
            arp_prev_active = 1;
        }
    }

    /* Redraw UI (only if changed, to stay within loop() time budget) */
    ui_draw(&ui, &engine, &arpeggio);
}

/* ------------------------------------------------------------------ */
/* audio() — called from audio interrupt, ~5.8 ms per 256 frames       */
/* Stereo interleaved L R, ±32767. ADD to out[], don't overwrite.      */
/* No screen, flash, or waiting allowed here.                          */
/* ------------------------------------------------------------------ */
void audio(int32_t *out, uint32_t frames)
{
    /* Process event queue */
    while (eq_tail != eq_head) {
        midi_event_t ev = event_queue[eq_tail];
        eq_tail = (eq_tail + 1) % EVENT_QUEUE_SIZE;

        switch (ev.type) {
        case 1: dx7_note_on(&engine, ev.note, ev.vel); break;
        case 2: dx7_note_off(&engine, ev.note); break;
        case 3: dx7_all_notes_off(&engine); break;
        }
    }

    /* Render DX7 audio */
    dx7_render(&engine, out, frames);
}
