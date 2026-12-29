#pragma once
#include <stdint.h>
// The pinned game exposes 17 discipline stat indices. 31 is the HUD's
// no-selection sentinel. Only an actual, selected discipline is dispatched.
#define BL_DISCIPLINE_COUNT 17
#define BL_DISCIPLINE_PRESS 0x800u
#define BL_DISCIPLINE_RELEASE 0x1000000u
struct bl_discipline_input { int held, pending; };
static inline int bl_discipline_valid(int id) { return id >= 0 && id < BL_DISCIPLINE_COUNT; }
static inline void bl_discipline_reset(struct bl_discipline_input *s) { s->held = 0; s->pending = -1; }
static inline uint32_t bl_discipline_sample(struct bl_discipline_input *s, uint32_t bits, int id, int eligible)
{
    if (!eligible) { bl_discipline_reset(s); return bits; }
    if (bits & BL_DISCIPLINE_PRESS) {
        if (!s->held) {
            s->held = bl_discipline_valid(id) ? 1 : 2;
            if (s->held == 1) s->pending = id;
        }
        if (s->held == 1) bits &= ~(BL_DISCIPLINE_PRESS | BL_DISCIPLINE_RELEASE);
    } else if (s->held) {
        if (s->held == 1) bits &= ~BL_DISCIPLINE_RELEASE;
        s->held = 0;
    }
    return bits;
}
static inline int bl_discipline_take(struct bl_discipline_input *s, int eligible)
{
    if (!eligible) { bl_discipline_reset(s); return -1; }
    int id = s->pending; s->pending = -1; return id;
}
