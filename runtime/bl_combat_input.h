#pragma once
#include <stdint.h>
#include <string.h>

// A press/release pair may arrive before the next render. Keep their order
// and process at most one edge per button per present so a fast tap is visible.
#define BL_COMBAT_QUEUE 16
struct bl_combat_button {
    uint8_t edges[BL_COMBAT_QUEUE], head, count, owned, sent;
};
static inline void bl_combat_cancel(struct bl_combat_button *b)
{
    b->head = b->count = b->owned = 0;
    if (b->sent) { b->edges[0] = 0; b->count = 1; }
}
static inline int bl_combat_edge(struct bl_combat_button *b,int down,int eligible)
{
    if (down) {
        if (b->owned) return 1;
        if (!eligible) return 0;
        b->owned = 1;
    } else {
        if (!b->owned) return 0;
        b->owned = 0;
    }
    if (b->count == BL_COMBAT_QUEUE) { bl_combat_cancel(b); return 1; }
    b->edges[(b->head + b->count++) % BL_COMBAT_QUEUE] = !!down;
    return 1;
}
// -1: nothing to send. Updating 'sent' is separate, in case the engine is not
// available yet. Cancel on scene/focus loss, then flush the release when ready.
static inline int bl_combat_take(struct bl_combat_button *b,int eligible)
{
    if (!eligible) bl_combat_cancel(b);
    if (!b->count) return -1;
    int down = b->edges[b->head];
    b->head = (b->head + 1) % BL_COMBAT_QUEUE; b->count--;
    if (b->sent == down) return -1;
    b->sent = (uint8_t)down;
    return down;
}
