/*
 * VioletRoom DX7 Engine — integer-only 6-op FM synthesis
 * For JieLi PI32v2 (no float, no stdlib, no 64-bit div)
 *
 * Fixed-point: Q16.16 for levels, 32-bit phase accumulators
 * Sine table: 10-bit (1024 entries), 16-bit signed values
 */

#include "dx7_engine.h"
#include "patches.h"

/* ------------------------------------------------------------------ */
/* Sine table — 1024 entries, Q15 (-32767..+32767)                     */
/* ------------------------------------------------------------------ */
/* Computed offline: sin(2π * i / 1024) * 32767                       */
/* Only first quadrant stored; symmetry gives the rest                */
static const int16_t sine_tab[256] = {
        0,   201,   402,   603,   804,  1005,  1206,  1406,
     1607,  1808,  2009,  2209,  2410,  2610,  2811,  3011,
     3211,  3411,  3611,  3811,  4011,  4210,  4409,  4608,
     4807,  5006,  5205,  5403,  5601,  5799,  5997,  6195,
     6392,  6589,  6786,  6982,  7179,  7375,  7571,  7766,
     7961,  8156,  8351,  8545,  8739,  8932,  9126,  9319,
     9511,  9703,  9895, 10087, 10278, 10469, 10659, 10849,
    11038, 11227, 11416, 11604, 11792, 11980, 12166, 12353,
    12539, 12724, 12909, 13094, 13278, 13462, 13645, 13827,
    14009, 14191, 14372, 14552, 14732, 14911, 15090, 15268,
    15446, 15623, 15799, 15975, 16150, 16325, 16499, 16672,
    16845, 17017, 17189, 17360, 17530, 17699, 17868, 18036,
    18204, 18371, 18537, 18702, 18867, 19031, 19194, 19357,
    19519, 19680, 19840, 20000, 20159, 20317, 20474, 20631,
    20787, 20942, 21096, 21249, 21402, 21554, 21705, 21855,
    22004, 22153, 22301, 22448, 22594, 22739, 22883, 23027,
    23169, 23311, 23452, 23592, 23731, 23869, 24006, 24143,
    24278, 24413, 24546, 24679, 24811, 24942, 25072, 25201,
    25329, 25456, 25582, 25707, 25831, 25954, 26077, 26198,
    26318, 26437, 26556, 26673, 26789, 26905, 27019, 27132,
    27244, 27355, 27466, 27575, 27683, 27790, 27896, 28001,
    28105, 28208, 28309, 28410, 28510, 28608, 28706, 28802,
    28897, 28992, 29085, 29177, 29268, 29358, 29446, 29534,
    29621, 29706, 29790, 29873, 29955, 30036, 30116, 30195,
    30272, 30349, 30424, 30498, 30571, 30643, 30713, 30783,
    30851, 30918, 30984, 31049, 31113, 31175, 31236, 31297,
    31356, 31413, 31470, 31525, 31580, 31633, 31684, 31735,
    31785, 31833, 31880, 31926, 31970, 32014, 32056, 32097,
    32137, 32176, 32213, 32249, 32284, 32318, 32350, 32382,
    32412, 32441, 32468, 32495, 32520, 32544, 32567, 32588,
    32609, 32628, 32646, 32662, 32678, 32692, 32705, 32717,
    32727, 32736, 32744, 32751, 32757, 32761, 32764, 32766,
};

/* Full-range sine: phase is 0..0xFFFFFFFF, returns Q15 */
static int32_t dx7_sine(uint32_t phase)
{
    /* Top 10 bits → 1024 entries via symmetry from 256 */
    uint32_t idx = phase >> 22;         /* 0..1023 */
    uint32_t quadrant = idx >> 8;       /* 0..3 */
    uint32_t pos = idx & 0xFF;          /* 0..255 */

    int32_t val;
    switch (quadrant) {
    case 0: val = sine_tab[pos]; break;
    case 1: val = sine_tab[255 - pos]; break;
    case 2: val = -sine_tab[pos]; break;
    case 3: val = -sine_tab[255 - pos]; break;
    default: val = 0; break;
    }
    return val;
}

/* ------------------------------------------------------------------ */
/* Note frequency table — MIDI note → phase increment                  */
/* At 48 kHz, phase_inc = freq * 2^32 / 48000                        */
/* ------------------------------------------------------------------ */
/* Covers notes 0-127. Computed: round(440 * 2^((n-69)/12) * 2^32/48000) */
/* We store 128 entries for direct lookup */
static const uint32_t note_freq[128] = {
    /* C-1 to B-1 (0-11) */
       715827,   758382,   803281,   850658,   900653,   953415,
      1009100,  1068873,  1132905,  1201375,  1274474,  1352403,
    /* C0 to B0 (12-23) */
      1431655,  1516764,  1606562,  1701317,  1801307,  1906830,
      2018200,  2137746,  2265810,  2402750,  2548948,  2704807,
    /* C1 to B1 (24-35) */
      2863311,  3033528,  3213124,  3402634,  3602614,  3813661,
      4036401,  4275493,  4531620,  4805501,  5097897,  5409614,
    /* C2 to B2 (36-47) */
      5726623,  6067057,  6426249,  6805269,  7205228,  7627322,
      8072803,  8550987,  9063241,  9611003, 10195795, 10819228,
    /* C3 to B3 (48-59) */
     11453246, 12134114, 12852499, 13610538, 14410457, 15254644,
     16145607, 17101974, 18126483, 19222006, 20391590, 21638457,
    /* C4 to B4 (60-71) — middle C is 60 */
     22906492, 24268228, 25704998, 27221076, 28820914, 30509289,
     32291214, 34203948, 36252966, 38444013, 40783181, 43276914,
    /* C5 to B5 (72-83) */
     45812984, 48536457, 51409997, 54442153, 57641828, 61018579,
     64582429, 68407896, 72505932, 76888026, 81566363, 86553828,
    /* C6 to B6 (84-95) */
     91625969, 97072914,102819994,108884306,115283656,122037158,
    129164858,136815793,145011865,153776052,163132726,173107657,
    /* C7 to B7 (96-107) */
    183251939,194145829,205639988,217768612,230567313,244074316,
    258329716,273631586,290023731,307552105,326265453,346215314,
    /* C8 to B8 (108-119) */
    366503878,388291658,411279977,435537224,461134627,488148633,
    516659433,547263173,580047462,615104210,652530906,692430629,
    /* C9 to B9 (120-127) */
    733007756,776583316,822559954,871074449,922269254,976297266,
    1033318866,1094526346,
};

/* ------------------------------------------------------------------ */
/* Output level → linear amplitude (Q16)                               */
/* DX7 output levels 0-99 map exponentially                           */
/* ------------------------------------------------------------------ */
static const uint16_t ol_to_amp[100] = {
        0,     1,     1,     1,     2,     2,     3,     3,
        4,     5,     6,     7,     8,    10,    11,    13,
       15,    18,    21,    24,    28,    32,    37,    43,
       50,    57,    66,    76,    87,   101,   116,   134,
      155,   179,   206,   238,   274,   316,   364,   420,
      485,   559,   644,   743,   857,   988,  1139,  1314,
     1515,  1747,  2015,  2323,  2679,  3089,  3563,  4109,
     4739,  5466,  6305,  7273,  8389,  9676, 11160, 12871,
    14844, 17120, 19745, 22771, 26262, 30290, 34937, 40298,
    46480, 53607, 61826, 71302, 82229, 94835,109378,126157,
    145516,167853,193628,223365,257660,297189,342726,395261,
    455921,525988,606823,699891,807289,931186,1073841,1238433,
    1428236,1647194,1899746,2190000,
};

/* Envelope rate → Q16 increment per sample */
/* DX7 rates 0-99: higher = faster. Rough approximation */
static const uint32_t env_rate_tab[100] = {
        1,     1,     2,     2,     3,     3,     4,     5,
        6,     7,     8,    10,    12,    14,    17,    20,
       23,    27,    32,    38,    44,    52,    61,    71,
       83,    97,   114,   133,   156,   183,   214,   250,
      293,   343,   401,   470,   550,   644,   754,   883,
     1033,  1210,  1417,  1660,  1943,  2276,  2665,  3122,
     3657,  4283,  5016,  5876,  6882,  8063,  9444, 11063,
    12958, 15177, 17776, 20822, 24391, 28573, 33469, 39207,
    45929, 53804, 63024, 73826, 86478, 101300,118663,139003,
    162831,190736,223414,261714,306585,359128,420750,492856,
    577356,676296,792025,927775,1086630,1272850,1490940,1746380,
    2045570,2396160,2806830,3288000,3851470,4511960,5285700,6193200,
    7256000,8500000,9955000,11600000,
};

/* ------------------------------------------------------------------ */
/* Unpack VMEM → voice                                                 */
/* ------------------------------------------------------------------ */
void dx7_unpack_voice(dx7_voice_t *v, const uint8_t *d)
{
    /* VMEM packed format: 6 ops × 17 bytes + 16 global bytes = 118 + 10 name */
    /* Ops are stored 6..1 (op6 first in VMEM) */
    for (int i = 0; i < 6; i++) {
        const uint8_t *p = d + i * 17;
        dx7_op_t *op = &v->ops[5 - i]; /* reverse: VMEM op6 = our ops[0] */

        op->rates[0]  = p[0];
        op->rates[1]  = p[1];
        op->rates[2]  = p[2];
        op->rates[3]  = p[3];
        op->levels[0] = p[4];
        op->levels[1] = p[5];
        op->levels[2] = p[6];
        op->levels[3] = p[7];
        op->bp         = p[8];
        op->ld         = p[9];
        op->rd         = p[10];
        op->lc         = p[11] & 0x03;
        op->rc         = (p[11] >> 2) & 0x03;
        op->rs         = p[12] & 0x07;
        op->pd         = (p[12] >> 3) & 0x0F;  /* detune 0-14, center=7 */
        op->ams        = p[13] & 0x03;
        op->kvs        = (p[13] >> 2) & 0x07;
        op->ol         = p[14];
        op->pm         = p[15] & 0x01;
        op->pc         = (p[15] >> 1) & 0x1F;
        op->pf         = p[16];
    }

    const uint8_t *g = d + 102;  /* global params start at byte 102 */
    v->prates[0]  = g[0];
    v->prates[1]  = g[1];
    v->prates[2]  = g[2];
    v->prates[3]  = g[3];
    v->plevels[0] = g[4];
    v->plevels[1] = g[5];
    v->plevels[2] = g[6];
    v->plevels[3] = g[7];

    v->algorithm  = g[8] & 0x1F;
    v->feedback   = (g[8] >> 5) & 0x07;
    v->oks        = g[9] & 0x01;
    v->lfs        = g[10];
    v->lfd        = g[11];
    v->lpmd       = g[12];
    v->lamd       = g[13];
    v->lfks       = g[14] & 0x01;
    v->lfw        = (g[14] >> 1) & 0x07;
    v->lpms       = (g[14] >> 4) & 0x07;
    v->trnp       = g[15];

    /* Name: bytes 118-127 */
    for (int i = 0; i < 10; i++) {
        uint8_t c = d[118 + i];
        v->name[i] = (c >= 32 && c < 127) ? (char)c : ' ';
    }
    v->name[10] = '\0';
}

/* ------------------------------------------------------------------ */
/* Algorithm tables — which ops are carriers, which modulate which     */
/* ------------------------------------------------------------------ */
/*
 * DX7 has 32 algorithms. Each defines a graph of 6 operators.
 * We encode: for each operator, which operator(s) feed into it,
 * and whether it's a carrier (goes to output).
 *
 * Modulator connections: mod_src[op] is a bitmask of which ops
 * feed into this op as modulators.
 * carrier[alg] is a bitmask of which ops are carriers.
 */

/* Carrier bitmask for each algorithm (bits 0-5 = ops 1-6) */
static const uint8_t alg_carriers[32] = {
    0x01, /* alg  1: op1 carrier */
    0x01, /* alg  2: op1 */
    0x01, /* alg  3: op1 */
    0x01, /* alg  4: op1 */
    0x03, /* alg  5: op1,op2 */
    0x03, /* alg  6: op1,op2 */
    0x03, /* alg  7: op1,op2 */
    0x03, /* alg  8: op1,op2 */
    0x03, /* alg  9: op1,op2 */
    0x07, /* alg 10: op1,op2,op3 */
    0x03, /* alg 11: op1,op2 */
    0x03, /* alg 12: op1,op2 */
    0x07, /* alg 13: op1,op2,op3 */
    0x07, /* alg 14: op1,op2,op3 */
    0x03, /* alg 15: op1,op2 */
    0x03, /* alg 16: op1,op2 */
    0x03, /* alg 17: op1,op2 */
    0x07, /* alg 18: op1,op2,op3 */
    0x07, /* alg 19: op1,op2,op3 */
    0x0D, /* alg 20: op1,op3,op4 */
    0x0F, /* alg 21: op1,op2,op3,op4 */
    0x07, /* alg 22: op1,op2,op3 */
    0x0F, /* alg 23: op1,op2,op3,op4 */
    0x1F, /* alg 24: op1,op2,op3,op4,op5 */
    0x0F, /* alg 25: op1,op2,op3,op4 */
    0x07, /* alg 26: op1,op2,op3 */
    0x0F, /* alg 27: op1,op2,op3,op4 */
    0x05, /* alg 28: op1,op3 */
    0x0F, /* alg 29: op1,op2,op3,op4 */
    0x07, /* alg 30: op1,op2,op3 */
    0x1F, /* alg 31: op1,op2,op3,op4,op5 */
    0x3F, /* alg 32: all 6 carriers */
};

/*
 * Modulator source for each op in each algorithm.
 * alg_mod[alg][op] = bitmask of ops that modulate this op.
 * Bit 0 = op1, bit 5 = op6.
 */
static const uint8_t alg_mod[32][6] = {
    /* alg  1 */ {0x02, 0x04, 0x08, 0x10, 0x20, 0x20}, /* 2→1, 3→2, 4→3, 5→4, 6→5, 6→6(fb) */
    /* alg  2 */ {0x02, 0x04, 0x08, 0x10, 0x20, 0x00},
    /* alg  3 */ {0x02, 0x04, 0x00, 0x10, 0x20, 0x20},
    /* alg  4 */ {0x02, 0x04, 0x00, 0x10, 0x20, 0x00},
    /* alg  5 */ {0x02, 0x00, 0x08, 0x10, 0x20, 0x20},
    /* alg  6 */ {0x02, 0x00, 0x08, 0x10, 0x20, 0x00},
    /* alg  7 */ {0x02, 0x00, 0x0C, 0x10, 0x20, 0x20},
    /* alg  8 */ {0x02, 0x04, 0x00, 0x10, 0x20, 0x00},
    /* alg  9 */ {0x02, 0x04, 0x00, 0x10, 0x20, 0x00},
    /* alg 10 */ {0x02, 0x00, 0x00, 0x10, 0x20, 0x20},
    /* alg 11 */ {0x02, 0x00, 0x08, 0x10, 0x20, 0x20},
    /* alg 12 */ {0x02, 0x04, 0x00, 0x10, 0x20, 0x00},
    /* alg 13 */ {0x02, 0x00, 0x00, 0x10, 0x20, 0x20},
    /* alg 14 */ {0x02, 0x00, 0x00, 0x10, 0x20, 0x20},
    /* alg 15 */ {0x02, 0x04, 0x08, 0x10, 0x20, 0x00},
    /* alg 16 */ {0x02, 0x04, 0x08, 0x10, 0x20, 0x20},
    /* alg 17 */ {0x02, 0x0C, 0x00, 0x10, 0x20, 0x20},
    /* alg 18 */ {0x02, 0x00, 0x04, 0x10, 0x20, 0x20},
    /* alg 19 */ {0x06, 0x00, 0x00, 0x10, 0x20, 0x20},
    /* alg 20 */ {0x00, 0x04, 0x00, 0x10, 0x20, 0x20},
    /* alg 21 */ {0x06, 0x00, 0x00, 0x18, 0x00, 0x20},
    /* alg 22 */ {0x02, 0x00, 0x00, 0x10, 0x20, 0x20},
    /* alg 23 */ {0x00, 0x00, 0x00, 0x10, 0x20, 0x20},
    /* alg 24 */ {0x00, 0x00, 0x00, 0x00, 0x20, 0x20},
    /* alg 25 */ {0x00, 0x00, 0x00, 0x00, 0x20, 0x20},
    /* alg 26 */ {0x00, 0x00, 0x08, 0x10, 0x20, 0x20},
    /* alg 27 */ {0x00, 0x00, 0x08, 0x00, 0x20, 0x20},
    /* alg 28 */ {0x02, 0x00, 0x08, 0x00, 0x20, 0x20},
    /* alg 29 */ {0x00, 0x00, 0x08, 0x00, 0x20, 0x20},
    /* alg 30 */ {0x00, 0x00, 0x08, 0x10, 0x00, 0x20},
    /* alg 31 */ {0x00, 0x00, 0x00, 0x00, 0x00, 0x20},
    /* alg 32 */ {0x00, 0x00, 0x00, 0x00, 0x00, 0x20},
};

/* ------------------------------------------------------------------ */
/* Operator frequency calculation                                      */
/* ------------------------------------------------------------------ */
static uint32_t calc_op_freq(const dx7_op_t *op, uint8_t note)
{
    if (op->pm == 0) {
        /* Ratio mode */
        uint32_t coarse = op->pc;
        if (coarse == 0) coarse = 1; /* 0.5 ratio → handle as 1 for simplicity */

        /* Base frequency from note */
        uint32_t base;
        if (note < 128)
            base = note_freq[note];
        else
            base = note_freq[127];

        /* Multiply by coarse ratio */
        uint32_t freq = base * coarse;

        /* Fine ratio: 0-99 maps to 1.00..1.99 (Q8 multiplier) */
        uint32_t fine_mult = 256 + ((uint32_t)op->pf * 256) / 100;
        freq = (freq >> 8) * fine_mult;

        /* Detune: pd is 0-14, center=7 */
        int32_t detune = (int32_t)op->pd - 7;
        if (detune != 0) {
            /* ~1 cent per detune step */
            freq += (freq >> 10) * detune;
        }

        /* Coarse==0 means ratio 0.5 */
        if (op->pc == 0) {
            freq >>= 1;
        }

        return freq;
    } else {
        /* Fixed frequency mode — approximate */
        /* pc = power of 10 (0-3: 1,10,100,1000 Hz) */
        /* pf = fine 0-99 */
        uint32_t base_hz;
        switch (op->pc & 3) {
        case 0: base_hz = 1; break;
        case 1: base_hz = 10; break;
        case 2: base_hz = 100; break;
        default: base_hz = 1000; break;
        }
        uint32_t hz = base_hz * (100 + op->pf);
        /* Convert Hz to phase increment: hz * 2^32 / 48000 */
        /* Avoid 64-bit: (hz * (2^32/48000)) ≈ hz * 89478 */
        return hz * 89478;
    }
}

/* ------------------------------------------------------------------ */
/* Envelope processing                                                 */
/* ------------------------------------------------------------------ */
static void env_trigger(dx7_op_state_t *os, const dx7_op_t *op)
{
    os->env_state = ENV_ATTACK;
    os->env_stage = 0;
    os->env_target = (int32_t)op->levels[0] << 10; /* Q16-ish */
    os->env_rate = env_rate_tab[op->rates[0] < 100 ? op->rates[0] : 99];
}

static void env_release(dx7_op_state_t *os, const dx7_op_t *op)
{
    os->env_state = ENV_RELEASE;
    os->env_target = 0;
    os->env_rate = env_rate_tab[op->rates[3] < 100 ? op->rates[3] : 99];
}

static void env_advance(dx7_op_state_t *os, const dx7_op_t *op)
{
    if (os->env_state == ENV_IDLE) return;

    /* Move toward target */
    if (os->env_level < os->env_target) {
        os->env_level += os->env_rate;
        if (os->env_level >= os->env_target) {
            os->env_level = os->env_target;
            goto next_stage;
        }
    } else if (os->env_level > os->env_target) {
        os->env_level -= os->env_rate;
        if (os->env_level <= os->env_target) {
            os->env_level = os->env_target;
            goto next_stage;
        }
    } else {
        goto next_stage;
    }
    return;

next_stage:
    if (os->env_state == ENV_RELEASE) {
        if (os->env_level <= 0) {
            os->env_state = ENV_IDLE;
            os->env_level = 0;
        }
        return;
    }

    os->env_stage++;
    if (os->env_stage >= 3) {
        /* Sustain at level 3 */
        os->env_state = ENV_SUSTAIN;
        os->env_target = (int32_t)op->levels[3] << 10;
        return;
    }

    /* Next decay stage */
    uint8_t stage = os->env_stage;
    os->env_target = (int32_t)op->levels[stage] << 10;
    os->env_rate = env_rate_tab[op->rates[stage] < 100 ? op->rates[stage] : 99];
}

/* ------------------------------------------------------------------ */
/* Engine init                                                         */
/* ------------------------------------------------------------------ */
void dx7_init(dx7_engine_t *e)
{
    for (int i = 0; i < DX7_MAX_POLY; i++) {
        e->notes[i].active = 0;
        e->notes[i].releasing = 0;
    }
    e->current_patch = 0;
    e->master_volume = 0x8000; /* Q16 = 0.5 */
    e->lfo_phase = 0;
    e->lfo_inc = 0;
}

/* ------------------------------------------------------------------ */
/* Load a patch                                                        */
/* ------------------------------------------------------------------ */
void dx7_load_patch(dx7_engine_t *e, uint8_t patch_num, const uint8_t *bank)
{
    if (patch_num >= 32) patch_num = 0;
    e->current_patch = patch_num;
    dx7_unpack_voice(&e->voice, bank + patch_num * 128);

    /* Set LFO increment */
    uint32_t lfo_hz = (uint32_t)e->voice.lfs;
    e->lfo_inc = lfo_hz * 89478; /* approx Hz to phase_inc */

    /* Kill all notes when changing patch */
    dx7_all_notes_off(e);
}

/* ------------------------------------------------------------------ */
/* Note on / off                                                       */
/* ------------------------------------------------------------------ */
void dx7_note_on(dx7_engine_t *e, uint8_t note, uint8_t velocity)
{
    dx7_note_t *slot = 0;

    /* Look for an idle slot, or steal oldest releasing */
    uint32_t oldest_age = 0;
    int oldest_idx = -1;

    for (int i = 0; i < DX7_MAX_POLY; i++) {
        if (!e->notes[i].active) {
            slot = &e->notes[i];
            break;
        }
        if (e->notes[i].releasing && e->notes[i].age > oldest_age) {
            oldest_age = e->notes[i].age;
            oldest_idx = i;
        }
    }

    if (!slot) {
        /* Steal oldest releasing, or oldest overall */
        if (oldest_idx >= 0) {
            slot = &e->notes[oldest_idx];
        } else {
            /* Steal oldest active note */
            oldest_age = 0;
            for (int i = 0; i < DX7_MAX_POLY; i++) {
                if (e->notes[i].age > oldest_age) {
                    oldest_age = e->notes[i].age;
                    oldest_idx = i;
                }
            }
            slot = &e->notes[oldest_idx >= 0 ? oldest_idx : 0];
        }
    }

    slot->note = note;
    slot->velocity = velocity;
    slot->active = 1;
    slot->releasing = 0;
    slot->age = 0;
    slot->lfo_phase = 0;

    /* Initialize operators */
    for (int i = 0; i < 6; i++) {
        dx7_op_state_t *os = &slot->ops[i];
        const dx7_op_t *op = &e->voice.ops[i];

        /* Phase: sync or free-run */
        if (e->voice.oks) os->phase = 0;

        /* Frequency */
        os->phase_inc = calc_op_freq(op, note);

        /* Output level with velocity sensitivity */
        uint32_t ol = op->ol;
        if (op->kvs > 0) {
            /* Scale output by velocity */
            int32_t vel_scale = ((int32_t)velocity - 64) * (int32_t)op->kvs;
            int32_t adj = (int32_t)ol + (vel_scale >> 3);
            if (adj < 0) adj = 0;
            if (adj > 99) adj = 99;
            ol = (uint32_t)adj;
        }
        os->output_level = ol_to_amp[ol];

        /* Trigger envelope */
        env_trigger(os, op);

        os->last_out = 0;
        os->last_out2 = 0;
    }
}

void dx7_note_off(dx7_engine_t *e, uint8_t note)
{
    for (int i = 0; i < DX7_MAX_POLY; i++) {
        if (e->notes[i].active && e->notes[i].note == note && !e->notes[i].releasing) {
            e->notes[i].releasing = 1;
            for (int j = 0; j < 6; j++) {
                env_release(&e->notes[i].ops[j], &e->voice.ops[j]);
            }
        }
    }
}

void dx7_all_notes_off(dx7_engine_t *e)
{
    for (int i = 0; i < DX7_MAX_POLY; i++) {
        e->notes[i].active = 0;
        e->notes[i].releasing = 0;
        for (int j = 0; j < 6; j++) {
            e->notes[i].ops[j].env_state = ENV_IDLE;
            e->notes[i].ops[j].env_level = 0;
        }
    }
}

/* ------------------------------------------------------------------ */
/* Render one note                                                     */
/* ------------------------------------------------------------------ */
static int32_t render_note(dx7_engine_t *e, dx7_note_t *n)
{
    int32_t op_out[6];
    uint8_t alg = e->voice.algorithm;
    uint8_t fb = e->voice.feedback;

    /* Compute each operator (6 down to 1) */
    for (int i = 5; i >= 0; i--) {
        dx7_op_state_t *os = &n->ops[i];
        const dx7_op_t *op = &e->voice.ops[i];

        /* Advance envelope */
        env_advance(os, op);

        /* Modulation input from connected ops */
        int32_t mod_input = 0;
        uint8_t mods = alg_mod[alg][i];
        for (int m = 0; m < 6; m++) {
            if (mods & (1 << m)) {
                if (m == i) {
                    /* Self-feedback */
                    if (fb > 0) {
                        int32_t fb_val = (os->last_out + os->last_out2) >> 1;
                        mod_input += fb_val >> (8 - fb);
                    }
                } else {
                    mod_input += op_out[m];
                }
            }
        }

        /* Phase modulation: mod_input is added to phase */
        uint32_t phase = os->phase + ((uint32_t)(mod_input << 8));

        /* Sine waveshaping */
        int32_t raw = dx7_sine(phase);

        /* Apply envelope and output level */
        /* env_level is ~Q10, output_level is from ol_to_amp */
        int32_t env = os->env_level;
        int32_t level = (env * os->output_level) >> 16;
        int32_t out = (raw * level) >> 15;

        /* Store for feedback and modulation routing */
        os->last_out2 = os->last_out;
        os->last_out = out;
        op_out[i] = out;

        /* Advance phase */
        os->phase += os->phase_inc;
    }

    /* Sum carriers */
    int32_t sum = 0;
    uint8_t carriers = alg_carriers[alg];
    for (int i = 0; i < 6; i++) {
        if (carriers & (1 << i)) {
            sum += op_out[i];
        }
    }

    /* Check if note has fully decayed */
    int all_idle = 1;
    if (n->releasing) {
        for (int i = 0; i < 6; i++) {
            if (n->ops[i].env_state != ENV_IDLE) {
                all_idle = 0;
                break;
            }
        }
        if (all_idle) {
            n->active = 0;
        }
    }

    n->age++;
    return sum;
}

/* ------------------------------------------------------------------ */
/* Render block of audio — called from audio() in main.c               */
/* Adds to out[] (stereo interleaved L R), ±32767                      */
/* ------------------------------------------------------------------ */
void dx7_render(dx7_engine_t *e, int32_t *out, uint32_t frames)
{
    for (uint32_t f = 0; f < frames; f++) {
        int32_t mix = 0;

        for (int n = 0; n < DX7_MAX_POLY; n++) {
            if (e->notes[n].active) {
                mix += render_note(e, &e->notes[n]);
            }
        }

        /* Apply master volume and clamp */
        mix = (mix * e->master_volume) >> 16;
        if (mix > 32767) mix = 32767;
        if (mix < -32767) mix = -32767;

        /* Stereo output */
        out[f * 2]     += mix;  /* L */
        out[f * 2 + 1] += mix;  /* R */
    }

    /* Advance global LFO */
    e->lfo_phase += e->lfo_inc * frames;
}
