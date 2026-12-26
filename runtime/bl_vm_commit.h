#ifndef BL_VM_COMMIT_H
#define BL_VM_COMMIT_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// The emulated Win32 page size is 4 KiB, independent of the host page size.
#define BL_GUEST_PAGE 4096u
static inline int bl_commit_range(uint32_t length, uint32_t offset, uint32_t size,
                                  uint32_t *first, uint32_t *last)
{
    if (!size || offset >= length || (uint64_t)offset + size > length) return 0;
    *first = offset / BL_GUEST_PAGE;
    *last = (uint32_t)(((uint64_t)offset + size + BL_GUEST_PAGE - 1) / BL_GUEST_PAGE);
    return 1;
}

// Do not touch reserved pages. Zero pages once at commit (including after a
// decommit); recommitting an already committed page preserves its contents.
static inline void bl_commit_pages(uint8_t *base, uint8_t *bits,
                                   uint32_t first, uint32_t last, int commit)
{
    for (uint32_t i = first; i < last; i++) {
        uint8_t mask = (uint8_t)(1u << (i % 8));
        if (commit) {
            if (!(bits[i / 8] & mask)) {
                memset(base + (size_t)i * BL_GUEST_PAGE, 0, BL_GUEST_PAGE);
                bits[i / 8] |= mask;
            }
        } else {
            bits[i / 8] &= (uint8_t)~mask;
        }
    }
}
#endif
