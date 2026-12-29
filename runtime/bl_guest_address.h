#pragma once
#include <stdint.h>
static inline int bl_arm64_target_ok(uint64_t base, uint32_t fn, uint64_t lo, uint64_t hi)
{
    if (!fn || (fn & 3) || hi <= lo || base > UINT64_MAX - fn) return 0;
    uint64_t target = base + fn;
    return target >= lo && target < hi && hi - target >= 4;
}
