/*
 * VioletRoom Arpeggiator
 */
#ifndef ARP_H
#define ARP_H

#include <stdint.h>

#define ARP_MAX_NOTES 12

/* Arp modes */
#define ARP_UP       0
#define ARP_DOWN     1
#define ARP_UPDOWN   2
#define ARP_RANDOM   3
#define ARP_NUM_MODES 4

typedef struct {
    uint8_t  notes[ARP_MAX_NOTES];
    uint8_t  count;
    uint8_t  pos;
    uint8_t  mode;
    uint8_t  octaves;       /* 1-4 */
    uint8_t  direction;     /* for up/down mode: 0=up, 1=down */
    uint8_t  current_oct;   /* current octave offset */
    uint16_t tempo_ms;      /* step interval in ms */
    uint32_t last_step;     /* millis of last step */
    uint8_t  enabled;
    uint8_t  current_note;  /* currently sounding note */
    uint8_t  note_active;   /* 1 if a note is sounding */
} arp_t;

void arp_init(arp_t *a);
void arp_set_mode(arp_t *a, uint8_t mode);
void arp_set_tempo(arp_t *a, uint16_t bpm);
void arp_add_note(arp_t *a, uint8_t note);
void arp_remove_note(arp_t *a, uint8_t note);
void arp_clear(arp_t *a);

/* Call from loop() with current millis.
 * Returns: 0 = no event, 1 = new note_on, 2 = note_off only
 * Sets *note and *velocity on note_on events */
uint8_t arp_tick(arp_t *a, uint32_t now, uint8_t *note, uint8_t *velocity);

const char *arp_mode_name(uint8_t mode);

#endif /* ARP_H */
