#include "bl_vm_commit.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    uint8_t mem[BL_GUEST_PAGE * 3], bits[1] = {0};
    uint32_t first, last;
    memset(mem, 0x5a, sizeof mem);
    assert(bl_commit_range(sizeof mem, 100, BL_GUEST_PAGE, &first, &last));
    assert(first == 0 && last == 2);
    bl_commit_pages(mem, bits, first, last, 1);
    assert(mem[0] == 0 && mem[2 * BL_GUEST_PAGE - 1] == 0 && mem[2 * BL_GUEST_PAGE] == 0x5a);
    mem[10] = 77;
    bl_commit_pages(mem, bits, 0, 1, 1);
    assert(mem[10] == 77);
    bl_commit_pages(mem, bits, 0, 1, 0);
    bl_commit_pages(mem, bits, 0, 1, 1);
    assert(mem[10] == 0);
    assert(!bl_commit_range(sizeof mem, sizeof mem - 1, 2, &first, &last));
    assert(!bl_commit_range(sizeof mem, UINT32_MAX, 2, &first, &last));
    assert(!bl_commit_range(sizeof mem, 0, 0, &first, &last));
    puts("guest commit checks passed");
}
