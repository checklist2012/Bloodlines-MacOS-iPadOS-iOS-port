#include "bl_dxt_decode.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    uint8_t out[64];
    uint8_t red[8] = {0x00,0xf8,0,0,0,0,0,0};
    memset(out, 0x7f, sizeof out);
    bl_dxt_decode(red, 8, out, 3, 2, 1);
    for (int i = 0; i < 6; i++)
        assert(out[4*i]==0 && out[4*i+1]==0 && out[4*i+2]==255 && out[4*i+3]==255);
    assert(out[24]==0x7f);
    uint8_t clear[8] = {0,0,0xff,0xff,0xff,0xff,0xff,0xff};
    bl_dxt_decode_block(clear, 1, out);
    assert(out[3] == 0 && out[63] == 0);
    uint8_t dxt3[16] = {0x0f,0x88,0,0,0,0,0,0,0,0xf8,0,0,0,0,0,0};
    bl_dxt_decode_block(dxt3, 3, out);
    assert(out[3]==255 && out[7]==0 && out[11]==136);
    uint8_t dxt5[16] = {0,255,0x3e,0,0,0,0,0,0,0xf8,0,0,0,0,0,0};
    bl_dxt_decode_block(dxt5, 5, out);
    assert(out[3]==0 && out[7]==255);
    puts("DXT fallback checks passed");
}
