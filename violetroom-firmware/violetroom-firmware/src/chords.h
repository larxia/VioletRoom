/*
 * VioletRoom Chord Engine — chord shapes and inversions
 * Maps a root note + chord type to up to 6 MIDI notes
 */
#ifndef CHORDS_H
#define CHORDS_H

#include <stdint.h>

#define CHORD_MAX_NOTES 6
#define NUM_CHORD_TYPES 12

/* Chord types */
#define CHORD_MAJ      0
#define CHORD_MIN      1
#define CHORD_7        2
#define CHORD_MAJ7     3
#define CHORD_MIN7     4
#define CHORD_DIM      5
#define CHORD_AUG      6
#define CHORD_SUS2     7
#define CHORD_SUS4     8
#define CHORD_ADD9     9
#define CHORD_MIN9     10
#define CHORD_MAJ9     11

typedef struct {
    uint8_t notes[CHORD_MAX_NOTES];
    uint8_t count;
} chord_t;

/* Get chord notes for a given root (MIDI note 0-127) and type */
void chord_get(chord_t *c, uint8_t root, uint8_t type, uint8_t inversion);

/* Get name string for a chord type */
const char *chord_type_name(uint8_t type);

#endif /* CHORDS_H */
