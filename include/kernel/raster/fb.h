#pragma once
#include <kernel/types.h>
#include <stdint.h>

typedef uint16_t FB_COLOR;

FB_COLOR make_color(uint8_t red, uint8_t green, uint8_t blue);
FB_COLOR black(void);
FB_COLOR white(void);

void fb_draw_pixel(int x, int y, FB_COLOR color);
void fb_draw_image(FB_COLOR *image, int width, int height, int pixels_per_line, int dest_x, int dest_y);
void fb_draw_rect(int width, int height, int dest_x, int dest_y, FB_COLOR color);
void fb_draw_text(char *text, int dest_x, int dest_y, FB_COLOR color);
extern void (*fb_update)(void);
void fb_scroll(int scrolllen);

int fb_get_width(void);
int fb_get_height(void);

void fb_init_secondary_backbuffer(void);
void fb_init_rgb(
    int red_field_pos, int red_mask_size,
    int green_field_pos, int green_mask_size,
    int blue_field_pos, int blue_mask_size,
    PHYSPTR framebuffer_base,
    int width, int height, int pitch, int bpp);
void fb_init_indexed(
    uint8_t *palette, int color_count,
    PHYSPTR framebuffer_base, int width, int height, int pitch, int bpp);
