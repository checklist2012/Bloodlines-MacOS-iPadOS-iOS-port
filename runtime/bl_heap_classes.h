#pragma once
#include <stdint.h>
#define MIN_SHIFT 4
#define MAX_SHIFT 30
#define HDR 16
#define NCLASSES (4 * (MAX_SHIFT + 1))
// Four size classes per doubling. Start at the highest set bit instead of
// searching every preceding size class on every heap request.
static inline uint64_t class_len(unsigned c) { return (uint64_t)(4 + c % 4) << (c / 4 - 2); }
static inline unsigned size_class(uint32_t size)
{
    uint64_t need = (uint64_t)size + HDR;
    unsigned c = 4u * (63u - (unsigned)__builtin_clzll(need));
    if (c < 4u * MIN_SHIFT) c = 4u * MIN_SHIFT;
    while (c < NCLASSES && (class_len(c) < need || class_len(c) % 16)) ++c;
    return c < NCLASSES ? c : NCLASSES;
}
