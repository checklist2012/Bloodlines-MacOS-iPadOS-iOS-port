#pragma once
#include <stdint.h>
#ifdef __OBJC__
@class CAMetalLayer;
void bl_ios_attach_layer(CAMetalLayer *layer, uint32_t refresh_rate);
#endif
void bl_ios_set_active(int active);
int bl_ios_active(void);
int bl_ios_guest_running(void);
uint32_t bl_ios_generation(void);
void bl_ios_wait_until_active(void);
void bl_ios_memory_warning(void);
int bl_ios_take_memory_warning(void);
void bl_ios_enqueue_text(uint8_t byte);
void bl_ios_set_text_input(int enabled);
int bl_ios_captured(void);
void bl_ios_enqueue_key(uint16_t mac, int down);
void bl_ios_enqueue_button(int button, int down);
// Normalized look axes, -1000..1000; sampled by the game thread.
void bl_ios_set_look(int x,int y);
void bl_ios_enqueue_motion(int dx, int dy);
void bl_ios_enqueue_position(uint32_t x, uint32_t y);
void bl_ios_guest_size(uint32_t *w, uint32_t *h);
void bl_ios_audio_prepare(void);
void bl_ios_audio_attach_output(void *unit);
void bl_ios_audio_set_active(int active);
int bl_ios_audio_render_allowed(void);
