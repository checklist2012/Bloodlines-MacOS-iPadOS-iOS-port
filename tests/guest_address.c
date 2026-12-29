#include "bl_guest_address.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    uint64_t base=0x100000000ull, lo=base+0x1000000, hi=base+0x4000000;
    assert(bl_arm64_target_ok(base,0x1000000,lo,hi));
    assert(bl_arm64_target_ok(base,0x3fffffc,lo,hi));
    assert(!bl_arm64_target_ok(base,0xf9403809,lo,hi));
    assert(!bl_arm64_target_ok(base,0x1000001,lo,hi));
    assert(!bl_arm64_target_ok(base,0x4000000,lo,hi));
    assert(!bl_arm64_target_ok(base,0,lo,hi));
    assert(!bl_arm64_target_ok(UINT64_MAX-8,16,lo,hi));
    puts("guest ARM64 callback address validation: OK");
}
