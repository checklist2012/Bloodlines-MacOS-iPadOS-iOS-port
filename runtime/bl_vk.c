#include "bl_input.h"

// Virtual key state from the window layer: bit 15 while down, bit 0 toggled on each press.
static uint8_t vk_down[256], vk_toggle[256];

void bl_input_vk(int vk, int down)
{
    vk &= 0xFF;
    if (vk == 1 || vk == 2 || (vk >= 4 && vk <= 6)) vk_toggle[vk] = 0;
    else if (down && !vk_down[vk]) vk_toggle[vk] ^= 1;
    vk_down[vk] = (uint8_t)(down != 0);
}

uint32_t bl_u32_GetKeyState_c(uint32_t key)
{
    key &= 0xFF;
    // SHORT result: the caller tests the sign bit or bit 0.
    return (vk_down[key] ? 0xFFFF8000u : 0) | vk_toggle[key];
}
