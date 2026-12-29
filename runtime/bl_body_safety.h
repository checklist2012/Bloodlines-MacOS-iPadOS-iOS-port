#pragma once
#include <stdint.h>
#define BL_MAX_BODY_BONES 256u
static inline int bl_body_active(uint32_t ent, uint32_t tracked, int placed)
{ return placed && ent && ent == tracked; }
static inline int bl_body_model_ok(uint32_t length, uint32_t count, uint32_t offset)
{
    return length >= 0xf8 && length <= 64u*1024u*1024u && count &&
           count <= BL_MAX_BODY_BONES && offset >= 0xf8 && offset <= length &&
           count <= (length - offset) / 0xa0;
}
