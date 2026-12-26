#pragma once
#include <stdint.h>
// Win32 virtual key and DirectInput scan code for an ANSI text byte.
struct bl_text_key { uint8_t vk,dik,shift; };
static inline struct bl_text_key bl_text_key_for(unsigned c)
{
    static const uint8_t letters[]={0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c};
    if(c>='a'&&c<='z')return (struct bl_text_key){(uint8_t)(c-32),letters[c-'a'],0};
    if(c>='A'&&c<='Z')return (struct bl_text_key){(uint8_t)c,letters[c-'A'],1};
    if(c>='0'&&c<='9')return (struct bl_text_key){(uint8_t)c,(uint8_t)(c=='0'?0x0b:1+c-'0'),0};
    static const struct {char plain,shifted;uint8_t vk,dik;} punctuation[]={
        {'1','!',0x31,0x02},{'2','@',0x32,0x03},{'3','#',0x33,0x04},
        {'4','$',0x34,0x05},{'5','%',0x35,0x06},{'6','^',0x36,0x07},
        {'7','&',0x37,0x08},{'8','*',0x38,0x09},{'9','(',0x39,0x0a},{'0',')',0x30,0x0b},
        {'-','_',0xbd,0x0c},{'=','+',0xbb,0x0d},{'[','{',0xdb,0x1a},{']','}',0xdd,0x1b},
        {';',':',0xba,0x27},{'\'','"',0xde,0x28},{'`','~',0xc0,0x29},{'\\','|',0xdc,0x2b},
        {',','<',0xbc,0x33},{'.','>',0xbe,0x34},{'/','?',0xbf,0x35}
    };
    for(unsigned i=0;i<sizeof punctuation/sizeof punctuation[0];i++){
        if(c==(unsigned char)punctuation[i].plain||c==(unsigned char)punctuation[i].shifted)
            return (struct bl_text_key){punctuation[i].vk,punctuation[i].dik,c==(unsigned char)punctuation[i].shifted};
    }
    switch(c){
        case 8:return (struct bl_text_key){8,0x0e,0};
        case 9:return (struct bl_text_key){9,0x0f,0};
        case 10:case 13:return (struct bl_text_key){13,0x1c,0};
        case 27:return (struct bl_text_key){27,1,0};
        case 32:return (struct bl_text_key){32,0x39,0};
    }
    return (struct bl_text_key){0,0,0};
}
