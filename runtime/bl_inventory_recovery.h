#pragma once
#include <stdint.h>
#include <string.h>

// The original player validation requires these basic items. Never grant
// arbitrary loot, cash, ammunition, powers or items the player already owns.
enum { BL_FISTS, BL_UNARMED, BL_WALLET, BL_KEYRING, BL_CLOTHES, BL_KIT_COUNT };
static const char *const bl_basic_kit[BL_KIT_COUNT] = {
    "item_w_fists", "item_w_unarmed", "item_g_wallet", "item_g_keyring", "item_a_lt_cloth"
};
static inline unsigned bl_inventory_repair_mask(unsigned owned, unsigned other, int alternative)
{
    if (alternative) return 0; // transformed claws are valid alternatives
    if (!owned && !other) return (1u << BL_KIT_COUNT) - 1u;
    // A player with only their baseline equipment, including the holstered
    // unarmed item, can legitimately be missing the fighting item. Do not
    // refill players with other equipment or recreate deliberately lost loot.
    if (!other && !(owned & (1u << BL_FISTS)) && (owned & (1u << BL_UNARMED)))
        return 1u << BL_FISTS;
    return 0;
}
