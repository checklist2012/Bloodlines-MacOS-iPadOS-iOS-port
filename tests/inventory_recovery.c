#include "bl_inventory_recovery.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    assert(bl_inventory_repair_mask(0,0,0)==31);
    assert(bl_inventory_repair_mask(31,0,0)==0);
    assert(bl_inventory_repair_mask(2,0,0)==1);
    assert(bl_inventory_repair_mask(30,0,0)==1);
    assert(bl_inventory_repair_mask(0,1,0)==0);
    assert(bl_inventory_repair_mask(2,1,0)==1);
    assert(bl_inventory_repair_mask(0,0,1)==0);
    assert(bl_inventory_repair_mask(2,0,1)==0);
    assert(bl_inventory_repair_mask(1,0,0)==0);
    puts("inventory recovery policy: OK");
}
