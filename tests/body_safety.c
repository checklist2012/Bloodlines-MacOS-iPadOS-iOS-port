#include "bl_body_safety.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    assert(!bl_body_active(0,0,1));
    assert(!bl_body_active(0x1000,0x2000,1));
    assert(!bl_body_active(0x1000,0x1000,0));
    assert(bl_body_active(0x1000,0x1000,1));
    assert(bl_body_model_ok(0x1000, 1, 0x100));
    assert(!bl_body_model_ok(0x100, 1, 0xf8));
    assert(!bl_body_model_ok(0x1000, 257, 0x100));
    assert(!bl_body_model_ok(0x1000, 1, 0xfffffff0));
    puts("body model safety: OK");
}
