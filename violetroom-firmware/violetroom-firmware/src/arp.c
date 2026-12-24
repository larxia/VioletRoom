/*
 * VioletRoom Arpeggiator
 */
#include "arp.h"

/* Simple pseudo-random for random mode (no stdlib) */
static uint32_t arp_rand_state = 12345;
static uint32_t arp_rand(void)
{
    arp_rand_state ^= arp_rand_state << 13;
    arp_rand_state ^= arp_rand_state >> 17;
    arp_rand_state ^= arp_rand_state << 5;
    return arp_rand_state;
}

void arp_init(arp_t *a)
{
    a->count = 0;
    a->pos = 0;
    a->mode = ARP_UP;
    a->octaves = 1;
    a->direction = 0;
    a->current_oct = 0;
    a->tempo_ms = 150; /* ~100 BPM 16th notes */
    a->last_step = 0;
    a->enabled = 0;
    a->current_note = 0;
    a->note_active = 0;
}

void arp_set_mode(arp_t *a, uint8_t mode)
{
    if (mode < ARP_NUM_MODES) a->mode = mode;
}

void arp_set_tempo(arp_t *a, uint16_t bpm)
{
    if (bpm < 20) bpm = 20;
    if (bpm > 300) bpm = 300;
    /* 16th notes: 60000 / bpm / 4 */
    a->tempo_ms = 15000 / bpm;
    if (a->tempo_ms < 50) a->tempo_ms = 50;
}

void arp_add_note(arp_t *a, uint8_t note)
{
    if (a->count >= ARP_MAX_NOTES) return;

    /* Insert sorted */
    uint8_t i;
    for (i = a->count; i > 0 && a->notes[i - 1] > note; i--) {
        a->notes[i] = a->notes[i - 1];
    }
    a->notes[i] = note;
    a->count++;
}

void arp_remove_note(arp_t *a, uint8_t note)
{
    for (uint8_t i = 0; i < a->count; i++) {
        if (a->notes[i] == note) {
            for (uint8_t j = i; j < a->count - 1; j++) {
                a->notes[j] = a->notes[j + 1];
            }
            a->count--;
            if (a->pos >= a->count && a->count > 0) {
                a->pos = 0;
            }
            return;
        }
    }
}

void arp_clear(arp_t *a)
{
    a->count = 0;
    a->pos = 0;
    a->current_oct = 0;
    a->direction = 0;
    a->note_active = 0;
}

static void arp_advance(arp_t *a)
{
    if (a->count == 0) return;

    switch (a->mode) {
    case ARP_UP:
        a->pos++;
        if (a->pos >= a->count) {
            a->pos = 0;
            a->current_oct++;
            if (a->current_oct >= a->octaves) a->current_oct = 0;
        }
        break;

    case ARP_DOWN:
        if (a->pos == 0) {
            if (a->current_oct == 0) {
                a->current_oct = a->octaves - 1;
            } else {
                a->current_oct--;
            }
            a->pos = a->count - 1;
        } else {
            a->pos--;
        }
        break;

    case ARP_UPDOWN:
        if (a->direction == 0) { /* going up */
            a->pos++;
            if (a->pos >= a->count) {
                if (a->current_oct < a->octaves - 1) {
                    a->current_oct++;
                    a->pos = 0;
                } else {
                    a->direction = 1;
                    a->pos = a->count > 1 ? a->count - 2 : 0;
                }
            }
        } else { /* going down */
            if (a->pos == 0) {
                if (a->current_oct > 0) {
                    a->current_oct--;
                    a->pos = a->count - 1;
                } else {
                    a->direction = 0;
                    a->pos = a->count > 1 ? 1 : 0;
                }
            } else {
                a->pos--;
            }
        }
        break;

    case ARP_RANDOM:
        a->pos = arp_rand() % a->count;
        a->current_oct = arp_rand() % a->octaves;
        break;
    }
}

uint8_t arp_tick(arp_t *a, uint32_t now, uint8_t *note, uint8_t *velocity)
{
    if (!a->enabled || a->count == 0) return 0;

    if (now - a->last_step < a->tempo_ms) return 0;

    a->last_step = now;

    /* Get current note */
    uint8_t n = a->notes[a->pos] + a->current_oct * 12;
    if (n > 127) n = 127;

    *note = n;
    *velocity = 100;

    a->current_note = n;
    a->note_active = 1;

    /* Advance to next position */
    arp_advance(a);

    return 1; /* note_on */
}

static const char *mode_names[ARP_NUM_MODES] = {
    "Up", "Down", "Up/Dn", "Rand",
};

const char *arp_mode_name(uint8_t mode)
{
    if (mode >= ARP_NUM_MODES) return "?";
    return mode_names[mode];
}
