#include "bl_discipline_input.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    struct bl_discipline_input s = {0,-1};
    const uint32_t p=BL_DISCIPLINE_PRESS, r=BL_DISCIPLINE_RELEASE;
    assert(bl_discipline_sample(&s,p|8,3,1)==8);
    assert(bl_discipline_take(&s,1)==3);
    assert(bl_discipline_sample(&s,p,3,1)==0);
    assert(bl_discipline_take(&s,1)==-1);
    assert(bl_discipline_sample(&s,r,3,1)==0);
    assert(bl_discipline_sample(&s,p,31,1)==p);
    assert(bl_discipline_take(&s,1)==-1);
    assert(bl_discipline_sample(&s,p,2,1)==p);
    assert(bl_discipline_sample(&s,r,2,1)==r);
    assert(bl_discipline_sample(&s,p,2,0)==p);
    assert(bl_discipline_take(&s,1)==-1);
    assert(bl_discipline_sample(&s,p,2,1)==0);
    assert(bl_discipline_take(&s,0)==-1);
    puts("discipline command routing: OK");
}
