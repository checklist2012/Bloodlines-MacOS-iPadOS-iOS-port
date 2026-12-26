#ifndef BL_DXT_DECODE_H
#define BL_DXT_DECODE_H
#include <stdint.h>
#include <stddef.h>

// Decode legacy DXT1/3/5 (DXT2/4 share the DXT3/5 block layout) to BGRA8.
// This is used only when the device cannot sample BC textures directly.
static inline uint16_t bl_dxt_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}
static inline void bl_dxt_rgb(uint16_t c, uint8_t out[4])
{
    unsigned r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    out[0] = (uint8_t)((b << 3) | (b >> 2));
    out[1] = (uint8_t)((g << 2) | (g >> 4));
    out[2] = (uint8_t)((r << 3) | (r >> 2));
    out[3] = 255;
}
static inline void bl_dxt_decode_block(const uint8_t *block, unsigned kind, uint8_t out[64])
{
    const uint8_t *color = block + (kind == 1 ? 0 : 8);
    uint16_t c0 = bl_dxt_u16(color), c1 = bl_dxt_u16(color + 2);
    uint8_t palette[4][4];
    bl_dxt_rgb(c0, palette[0]); bl_dxt_rgb(c1, palette[1]);
    for (unsigned j = 0; j < 3; j++) {
        palette[2][j] = (uint8_t)(kind != 1 || c0 > c1 ? (2u * palette[0][j] + palette[1][j]) / 3u
                                                     : (palette[0][j] + palette[1][j]) / 2u);
        palette[3][j] = (uint8_t)(kind != 1 || c0 > c1 ? (palette[0][j] + 2u * palette[1][j]) / 3u : 0);
    }
    palette[2][3] = 255; palette[3][3] = kind == 1 && c0 <= c1 ? 0 : 255;
    uint8_t a[8] = {0};
    uint64_t alpha = 0;
    if (kind == 5) {
        a[0] = block[0]; a[1] = block[1];
        unsigned den = a[0] > a[1] ? 7u : 5u;
        for (unsigned i = 1; i < den; i++)
            a[i+1] = (uint8_t)(((den-i)*a[0] + i*a[1]) / den);
        if (den == 5) { a[6] = 0; a[7] = 255; }
        for (unsigned i = 0; i < 6; i++) alpha |= (uint64_t)block[i+2] << (8*i);
    }
    for (unsigned i = 0; i < 16; i++) {
        unsigned idx = (color[4 + i/4] >> (2*(i%4))) & 3;
        for (unsigned k = 0; k < 4; k++) out[4*i+k] = palette[idx][k];
        if (kind == 3) out[4*i+3] = (uint8_t)(((block[i/2] >> (4*(i%2))) & 15)*17);
        if (kind == 5) out[4*i+3] = a[(alpha >> (3*i)) & 7];
    }
}
static inline void bl_dxt_decode(const uint8_t *src, size_t pitch, uint8_t *dst,
                                 uint32_t w, uint32_t h, unsigned kind)
{
    unsigned bytes = kind == 1 ? 8 : 16;
    for (uint32_t by = 0; by < h; by += 4) {
        for (uint32_t bx = 0; bx < w; bx += 4) {
            uint8_t rgba[64];
            bl_dxt_decode_block(src + (size_t)(by/4)*pitch + (size_t)(bx/4)*bytes, kind, rgba);
            for (unsigned y = 0; y < 4 && by+y < h; y++)
                for (unsigned x = 0; x < 4 && bx+x < w; x++)
                    for (unsigned k = 0; k < 4; k++)
                        dst[((size_t)(by+y)*w+bx+x)*4+k] = rgba[(y*4+x)*4+k];
        }
    }
}
#endif
