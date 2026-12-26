#include "bl_text_key.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    struct bl_text_key x=bl_text_key_for('a');assert(x.vk=='A'&&x.dik==0x1e&&!x.shift);
    x=bl_text_key_for('Z');assert(x.vk=='Z'&&x.dik==0x2c&&x.shift);
    for(unsigned c='1';c<='9';c++){x=bl_text_key_for(c);assert(x.vk==c&&x.dik==c-'0'+1&&!x.shift);}
    x=bl_text_key_for('0');assert(x.vk=='0'&&x.dik==0x0b);
    x=bl_text_key_for('@');assert(x.vk=='2'&&x.dik==3&&x.shift);
    x=bl_text_key_for('_');assert(x.vk==0xbd&&x.shift);
    x=bl_text_key_for(8);assert(x.vk==8&&x.dik==0x0e);
    x=bl_text_key_for(13);assert(x.vk==13&&x.dik==0x1c);
    x=bl_text_key_for(0xe9);assert(!x.vk&&!x.dik);
    puts("ANSI text key mapping: OK");
}
