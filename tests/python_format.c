// No game files or Apple SDK needed: emulate only the 32-bit guest address base.
#include "bl_win32.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

static unsigned char guest[4096];
uint64_t bl_ptrofs;
static void args_double(uint32_t addr, double d) { memcpy(guest + addr, &d, 8); }

int main(void)
{
    bl_ptrofs = (uintptr_t)guest;
    const uint32_t dst = 64, fmt = 256, args = 512;
    strcpy((char *)guest + fmt, "%.17g");
    args_double(args, 1.25);
    assert(bl_msvcrt_vsprintf_c(dst, fmt, args) == 4);
    assert(!strcmp((char *)guest + dst, "1.25"));

    strcpy((char *)guest + fmt, "%.3f");
    args_double(args, -3.125);
    assert(bl_msvcrt_vsprintf_c(dst, fmt, args) == 6);
    assert(!strcmp((char *)guest + dst, "-3.125"));

    // Legacy _snprintf must not overwrite exact-fit final byte with NUL.
    memset(guest + dst, 'X', 9);
    assert(bl_msvcrt_vsnprintf_c(dst, 6, fmt, args) == 6);
    assert(!memcmp(guest + dst, "-3.125XXX", 9));
    memset(guest + dst, 'X', 9);
    assert(bl_msvcrt_vsnprintf_c(dst, 4, fmt, args) == UINT32_MAX);
    assert(!memcmp(guest + dst, "-3.1XXXXX", 9));
    assert(bl_msvcrt_vsnprintf_c(dst, 7, fmt, args) == 6);
    assert(!memcmp(guest + dst, "-3.125\0XX", 9));
    assert(bl_msvcrt_vsnprintf_c(0, 0, fmt, args) == UINT32_MAX);
    strcpy((char *)guest + fmt, "");
    assert(bl_msvcrt_vsnprintf_c(0, 0, fmt, args) == 0);

    // Large width with a tiny destination: no huge temporary or overwrite.
    strcpy((char *)guest + fmt, "%100000d");
    uint32_t val = 42; memcpy(guest + args, &val, 4);
    memset(guest + dst, 'X', 9);
    assert(bl_msvcrt_vsnprintf_c(dst, 4, fmt, args) == UINT32_MAX);
    assert(!memcmp(guest + dst, "    XXXXX", 9));
    assert(bl_format(NULL, 0, (char *)guest + fmt, args) == 100000);

    // x86 varargs are 4-byte slots, including unaligned binary64 values.
    strcpy((char *)guest + fmt, "%d %.2f");
    val = 7; memcpy(guest + args, &val, 4); args_double(args + 4, 2.5);
    assert(bl_msvcrt_vsprintf_c(dst, fmt, args) == 6);
    assert(!strcmp((char *)guest + dst, "7 2.50"));
    puts("Python CRT formatting: float ABI, bounds, exact fit, length: OK");
}
