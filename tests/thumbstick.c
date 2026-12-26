#include "bl_thumbstick.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    assert(!bl_stick_walk(.1f,-.1f));
    assert(bl_stick_walk(-.7f,-.7f)==(BL_STICK_A|BL_STICK_W));
    assert(bl_stick_walk(.7f,.7f)==(BL_STICK_D|BL_STICK_S));
    assert(!bl_stick_walk(0,0));
    int x,y;
    bl_stick_look(.1f,.1f,&x,&y);assert(!x&&!y);
    bl_stick_look(1,0,&x,&y);assert(x==1000&&!y);
    bl_stick_look(0,-1,&x,&y);assert(!x&&y==-1000);
    bl_stick_look(.5f,0,&x,&y);assert(x>0&&x<500&&!y);
    puts("thumbstick: OK");
}
