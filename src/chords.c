/*
 * VioletRoom Chord Engine
 */
#include "chords.h"

/* Interval patterns for each chord type (semitones from root) */
static const uint8_t chord_intervals[NUM_CHORD_TYPES][6] = {
    /* MAJ    */ {0, 4, 7, 0, 0, 0},
    /* MIN    */ {0, 3, 7, 0, 0, 0},
    /* 7      */ {0, 4, 7, 10, 0, 0},
    /* MAJ7   */ {0, 4, 7, 11, 0, 0},
    /* MIN7   */ {0, 3, 7, 10, 0, 0},
    /* DIM    */ {0, 3, 6, 0, 0, 0},
    /* AUG    */ {0, 4, 8, 0, 0, 0},
    /* SUS2   */ {0, 2, 7, 0, 0, 0},
    /* SUS4   */ {0, 5, 7, 0, 0, 0},
    /* ADD9   */ {0, 4, 7, 14, 0, 0},
    /* MIN9   */ {0, 3, 7, 10, 14, 0},
    /* MAJ9   */ {0, 4, 7, 11, 14, 0},
};

static const uint8_t chord_sizes[NUM_CHORD_TYPES] = {
    3, 3, 4, 4, 4, 3, 3, 3, 3, 4, 5, 5,
};

static const char *chord_names[NUM_CHORD_TYPES] = {
    "Maj", "Min", "7", "Maj7", "Min7", "Dim",
    "Aug", "Sus2", "Sus4", "Add9", "Min9", "Maj9",
};

void chord_get(chord_t *c, uint8_t root, uint8_t type, uint8_t inversion)
{
    if (type >= NUM_CHORD_TYPES) type = 0;

    uint8_t size = chord_sizes[type];
    c->count = size;

    /* Build base chord */
    for (uint8_t i = 0; i < size; i++) {
        c->notes[i] = root + chord_intervals[type][i];
    }

    /* Apply inversion: move bottom notes up an octave */
    uint8_t inv = inversion % size;
    for (uint8_t i = 0; i < inv; i++) {
        c->notes[i] += 12;
    }

    /* Sort ascending (simple bubble for ≤6 elements) */
    for (uint8_t i = 0; i < size - 1; i++) {
        for (uint8_t j = i + 1; j < size; j++) {
            if (c->notes[j] < c->notes[i]) {
                uint8_t tmp = c->notes[i];
                c->notes[i] = c->notes[j];
                c->notes[j] = tmp;
            }
        }
    }

    /* Clamp to MIDI range */
    for (uint8_t i = 0; i < size; i++) {
        if (c->notes[i] > 127) c->notes[i] = 127;
    }
}

const char *chord_type_name(uint8_t type)
{
    if (type >= NUM_CHORD_TYPES) return "?";
    return chord_names[type];
}
