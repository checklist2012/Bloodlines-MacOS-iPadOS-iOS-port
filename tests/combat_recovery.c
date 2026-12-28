#include "bl_combat_recovery.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    const uint32_t press[] = {1, 0x800, 0x400000};
    const uint32_t release[] = {0x800000, 0x1000000, 0};
    for (int i=0; i<3; i++) {
        struct bl_recovery_button b = {0};
        uint32_t p=press[i], r=release[i], movement=8;
        bl_recovery_edge(&b, 1, 1);
        assert(bl_recovery_sample(&b,movement,0,p,r,1)==(movement|p));
        assert(bl_recovery_sample(&b,movement,0,p,r,1)==(movement|p));
        bl_recovery_edge(&b, 0, 1);
        assert(bl_recovery_sample(&b,movement,0,p,r,1)==(movement|r));
        assert(bl_recovery_sample(&b,movement,0,p,r,1)==movement);
        // A tap between two command ticks must not disappear.
        bl_recovery_edge(&b,1,1); bl_recovery_edge(&b,0,1);
        assert(bl_recovery_sample(&b,0,0,p,r,1)==p);
        assert(bl_recovery_sample(&b,0,0,p,r,1)==r);
        // Native presses also need a matching release if the engine loses it.
        bl_recovery_edge(&b,1,1);
        assert(bl_recovery_sample(&b,p|movement,0,p,r,1)==(p|movement));
        bl_recovery_edge(&b,0,1);
        assert(bl_recovery_sample(&b,movement,0,p,r,1)==(movement|r));
        assert(bl_recovery_sample(&b,movement,0,p,r,1)==movement);
        // A fast native tap may carry both edges in the same command.
        bl_recovery_edge(&b,1,1); bl_recovery_edge(&b,0,1);
        assert(bl_recovery_sample(&b,p|r,0,p,r,1)==p);
        assert(bl_recovery_sample(&b,r,0,p,r,1)==r);
        assert(bl_recovery_sample(&b,0,0,p,r,1)==0);
        bl_recovery_edge(&b,1,1);
        assert(bl_recovery_sample(&b,p,0,p,r,1)==p);
        bl_recovery_edge(&b,0,1);
        assert(bl_recovery_sample(&b,p,0,p,r,1)==p);
        assert(bl_recovery_sample(&b,0,0,p,r,1)==r);
        // Suppression cancels pending presses rather than replaying them.
        bl_recovery_edge(&b,1,1);
        assert(bl_recovery_sample(&b,movement,p,p,r,1)==movement);
        assert(bl_recovery_sample(&b,movement,0,p,r,1)==movement);
        // Menu/focus loss and a masked release must not synthesize actions.
        bl_recovery_edge(&b,1,1);
        assert(bl_recovery_sample(&b,0,0,p,r,0)==0);
        assert(bl_recovery_sample(&b,0,0,p,r,1)==0);
        bl_recovery_edge(&b,1,1);
        assert(bl_recovery_sample(&b,0,0,p,r,1)==p);
        bl_recovery_edge(&b,0,1);
        assert(bl_recovery_sample(&b,0,r,p,r,1)==0);
    }
    puts("combat recovery: OK");
}
