#pragma once
#include <math.h>
// Shared, UIKit-independent floating-stick response. Coordinates are normalized.
enum { BL_STICK_A=1, BL_STICK_W=2, BL_STICK_S=4, BL_STICK_D=8 };
static inline unsigned bl_stick_walk(float x, float y)
{
    const float dead=.24f;
    return (x < -dead ? BL_STICK_A : x > dead ? BL_STICK_D : 0) |
           (y < -dead ? BL_STICK_W : y > dead ? BL_STICK_S : 0);
}
static inline void bl_stick_look(float x, float y, int *out_x, int *out_y)
{
    float r=hypotf(x,y);
    if(r<=.18f) { *out_x=*out_y=0; return; }
    float strength=fminf(1,(r-.18f)/.82f);
    strength*=strength;
    *out_x=(int)lroundf(1000*strength*x/r);
    *out_y=(int)lroundf(1000*strength*y/r);
}
