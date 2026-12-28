#pragma once
#include <stdint.h>
#include <string.h>

// The compatibility layer supplies missing user-command bits only. The game
// still owns weapon selection, cooldowns, resources, damage and prediction.
struct bl_recovery_button { uint8_t held, pending, forwarded; };
static inline void bl_recovery_edge(struct bl_recovery_button *b, int down, int eligible)
{
    if (!eligible) { memset(b, 0, sizeof *b); return; }
    if (down && !b->held) b->pending = 1;
    b->held = !!down;
}
static inline uint32_t bl_recovery_sample(struct bl_recovery_button *b, uint32_t bits,
        uint32_t blocked, uint32_t press, uint32_t release, int eligible)
{
    if (!eligible || (blocked & press)) {
        memset(b, 0, sizeof *b);
        return bits;
    }
    int want = b->held || b->pending;
    b->pending = 0;
    if (want) {
        // Preserve the native press, but remember it too: a release may be
        // lost by a trackpad tap or consumed before the next command tick.
        bits = (bits | press) & ~release;
        b->forwarded = 1;
    } else if (b->forwarded) {
        // The native input can report one last press on the release tick.
        // Wait until that press is gone before closing the delivered edge.
        if (!(bits & press)) {
            bits |= release & ~blocked;
            b->forwarded = 0;
        }
    }
    return bits;
}
