/*
 * VioletRoom DX7 Engine — integer-only 6-op FM synthesis
 * For JieLi PI32v2 (no float, no stdlib)
 */
#ifndef DX7_ENGINE_H
#define DX7_ENGINE_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Constants                                                           */
/* ------------------------------------------------------------------ */
#define DX7_NUM_OPS       6
#define DX7_NUM_VOICES    32
#define DX7_VOICE_SIZE    128   /* VMEM packed size */
#define DX7_MAX_POLY      8     /* max simultaneous notes */
#define DX7_SAMPLE_RATE   48000
#define DX7_BLOCK_SIZE    256

/* Envelope states */
#define ENV_IDLE    0
#define ENV_ATTACK  1
#define ENV_DECAY   2
#define ENV_SUSTAIN 3
#define ENV_RELEASE 4

/* ------------------------------------------------------------------ */
/* Types                                                               */
/* ------------------------------------------------------------------ */

/* Per-operator unpacked parameters (from VMEM) */
typedef struct {
    uint8_t rates[4];       /* EG rates R1-R4 */
    uint8_t levels[4];      /* EG levels L1-L4 */
    uint8_t bp;             /* breakpoint */
    uint8_t ld;             /* left depth */
    uint8_t rd;             /* right depth */
    uint8_t lc;             /* left curve */
    uint8_t rc;             /* right curve */
    uint8_t rs;             /* rate scaling */
    uint8_t ams;            /* amplitude mod sensitivity */
    uint8_t kvs;            /* key velocity sensitivity */
    uint8_t ol;             /* output level 0-99 */
    uint8_t pm;             /* osc mode (0=ratio, 1=fixed) */
    uint8_t pc;             /* freq coarse */
    uint8_t pf;             /* freq fine */
    uint8_t pd;             /* detune -7..+7 */
} dx7_op_t;

/* Full unpacked voice */
typedef struct {
    dx7_op_t ops[6];
    uint8_t  prates[4];     /* pitch EG rates */
    uint8_t  plevels[4];    /* pitch EG levels */
    uint8_t  algorithm;     /* 0-31 */
    uint8_t  feedback;      /* 0-7 */
    uint8_t  oks;           /* oscillator key sync */
    uint8_t  lfs;           /* LFO speed */
    uint8_t  lfd;           /* LFO delay */
    uint8_t  lpmd;          /* LFO pitch mod depth */
    uint8_t  lamd;          /* LFO amp mod depth */
    uint8_t  lfks;          /* LFO key sync */
    uint8_t  lfw;           /* LFO wave (0-5) */
    uint8_t  lpms;          /* LFO pitch mod sensitivity */
    uint8_t  trnp;          /* transpose */
    char     name[11];      /* 10 chars + null */
} dx7_voice_t;

/* Operator runtime state */
typedef struct {
    uint32_t phase;         /* phase accumulator */
    uint32_t phase_inc;     /* phase increment per sample */
    int32_t  env_level;     /* current envelope level (Q16) */
    int32_t  env_target;    /* envelope target (Q16) */
    int32_t  env_rate;      /* envelope rate (Q16 per sample) */
    uint8_t  env_state;     /* ENV_IDLE..ENV_RELEASE */
    uint8_t  env_stage;     /* which of the 4 stages */
    int32_t  output_level;  /* scaled output level (Q16) */
    int32_t  last_out;      /* previous sample (for feedback) */
    int32_t  last_out2;     /* 2nd previous (for feedback avg) */
} dx7_op_state_t;

/* Note slot */
typedef struct {
    dx7_op_state_t ops[6];
    uint8_t  note;          /* MIDI note */
    uint8_t  velocity;      /* MIDI velocity */
    uint8_t  active;        /* 1 = sounding */
    uint8_t  releasing;     /* 1 = in release */
    uint32_t age;           /* sample counter since note-on */
    int32_t  lfo_phase;     /* per-note LFO phase */
} dx7_note_t;

/* Engine state */
typedef struct {
    dx7_voice_t  voice;              /* current unpacked voice */
    dx7_note_t   notes[DX7_MAX_POLY];
    uint8_t      current_patch;      /* 0-31 */
    int32_t      master_volume;      /* Q16, default 0x8000 */
    uint32_t     lfo_phase;          /* global LFO phase */
    uint32_t     lfo_inc;            /* LFO phase increment */
} dx7_engine_t;

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */

void dx7_init(dx7_engine_t *e);
void dx7_load_patch(dx7_engine_t *e, uint8_t patch_num, const uint8_t *vmem_bank);
void dx7_note_on(dx7_engine_t *e, uint8_t note, uint8_t velocity);
void dx7_note_off(dx7_engine_t *e, uint8_t note);
void dx7_all_notes_off(dx7_engine_t *e);
void dx7_render(dx7_engine_t *e, int32_t *out, uint32_t frames);

/* Unpack one VMEM voice into a dx7_voice_t */
void dx7_unpack_voice(dx7_voice_t *v, const uint8_t *vmem);

#endif /* DX7_ENGINE_H */
