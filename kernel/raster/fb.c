#include "fbtty.h"
#include "psf.h"
#include <assert.h>
#include <kernel/io/co.h>
#include <kernel/lib/strutil.h>
#include <kernel/mem/heap.h>
#include <kernel/mem/vmm.h>
#include <kernel/raster/fb.h>
#include <kernel/types.h>
#include <stddef.h>
#include <stdint.h>

/******************************** Configuration *******************************/

/*
 * Draws damage region before drawing the content.
 *
 * WARNING: This can cause a LOT of flickering colors! YOU'VE BEEN WARNED.
 */
static bool const CONFIG_SHOW_DAMAGE = false;

/******************************************************************************/

FB_COLOR make_color(uint8_t red, uint8_t green, uint8_t blue) {
    return (((uint32_t)(red >> 3)) << 10) |
           (((uint32_t)(green >> 3)) << 5) |
           ((FB_COLOR)(blue >> 3));
}

FB_COLOR black(void) {
    return make_color(0, 0, 0);
}

FB_COLOR white(void) {
    return make_color(255, 255, 255);
}

static int s_width;
static int s_height;
static int s_bpp;
static int s_damage_first_y = -1;
static int s_damage_last_y = -1;
static int s_damage_first_x = -1;
static int s_damage_last_x = -1;

static FB_COLOR *s_backbuffer; /* first-stage back buffer */
#define USE_TWO_STAGE_BACKBUFFER
#ifdef USE_TWO_STAGE_BACKBUFFER
static void *s_backbuffer2; /* second-stage back buffer, or s_fbbase if there's not enough memory */
#endif

static void include_damage(int from_x, int from_y, int to_x, int to_y) {
    if ((s_damage_first_y == -1) || (from_y < s_damage_first_y)) {
        s_damage_first_y = from_y;
    }
    if ((s_damage_last_y == -1) || (s_damage_last_y < to_y)) {
        s_damage_last_y = to_y;
    }
    if ((s_damage_first_x == -1) || (from_x < s_damage_first_x)) {
        s_damage_first_x = from_x;
    }
    if ((s_damage_last_x == -1) || (s_damage_last_x < to_x)) {
        s_damage_last_x = to_x;
    }
}

void fb_draw_pixel(int x, int y, FB_COLOR color) {
    if (s_backbuffer == nullptr) {
        return;
    }
    size_t base_offset = (y * s_width) + x;
    (s_backbuffer)[base_offset] = color;
    include_damage(x, y, x, y);
}

void fb_draw_image(FB_COLOR *image, int width, int height, int pixels_per_line, int dest_x, int dest_y) {
    if (width == s_width && pixels_per_line == width && dest_x == 0) {
        FB_COLOR *dest = &s_backbuffer[dest_y * pixels_per_line];
        size_t copy_size = (sizeof(*dest) * width) * height;
        bool can_32bit = (copy_size % 4) == 0;
        if (can_32bit) {
            copy_size /= 4;
            vmemcpy32(dest, image, copy_size);
        } else {
            vmemcpy(dest, image, copy_size);
        }
        include_damage(dest_x, dest_y, dest_x + width - 1, dest_y + height - 1);
        return;
    }
    size_t base_offset = (dest_y * s_width) + dest_x;
    FB_COLOR *src_line = image;
    FB_COLOR *dest_line = &s_backbuffer[base_offset];
    size_t line_copy_size = sizeof(*dest_line) * width;
    bool can_32bit = (line_copy_size % 4) == 0;
    if (can_32bit) {
        line_copy_size /= 4;
        for (int src_y = 0; src_y < height; src_y++) {
            vmemcpy32(dest_line, src_line, line_copy_size);
            src_line += pixels_per_line;
            dest_line += s_width;
        }
    } else {
        for (int src_y = 0; src_y < height; src_y++) {
            vmemcpy(dest_line, src_line, line_copy_size);
            src_line += pixels_per_line;
            dest_line += s_width;
        }
    }
    include_damage(dest_x, dest_y, dest_x + width - 1, dest_y + height - 1);
}

void fb_draw_rect(int width, int height, int dest_x, int dest_y, FB_COLOR color) {
    size_t base_offset = (dest_y * s_width) + dest_x;
    FB_COLOR *dest_line = &s_backbuffer[base_offset];
    for (int src_y = 0; src_y < height; src_y++) {
        for (int src_x = 0; src_x < width; src_x++) {
            dest_line[src_x] = color;
        }
        dest_line += s_width;
    }
    include_damage(dest_x, dest_y, dest_x + width - 1, dest_y + height - 1);
}

void fb_draw_text(char *text, int dest_x, int dest_y, FB_COLOR color) {
    size_t base_offset = (dest_y * s_width) + dest_x;
    size_t width = 0;
    for (char *nextchar = text; *nextchar != '\0'; nextchar++) {
        /* TODO: Decode UTF-8 */
        uint8_t const *glyph = psf_getglyph(*nextchar);
        uint8_t const *src_line = glyph;
        FB_COLOR *dest_line = &s_backbuffer[base_offset];
        for (int l = 0; l < psf_getheight(); l++) {
            uint8_t const *src_pixel = src_line;
            FB_COLOR *dest_pixel = dest_line;
            uint8_t mask = 0x80;
            for (int c = 0; c < psf_getwidth(); c++, mask >>= 1U, dest_pixel++) {
                if (*src_pixel == 0) {
                    mask = 0x7f;
                    src_pixel++;
                    c += (8 - (c % 8)) - 1;
                    continue;
                }
                if (mask == 0) {
                    mask = 0x80;
                    src_pixel++;
                }
                if (*src_pixel & mask) {
                    *dest_pixel = color;
                }
            }
            src_line += psf_getbytesperline();
            dest_line += s_width;
        }
        base_offset += psf_getwidth();
        width += psf_getwidth();
    }
    include_damage(dest_x, dest_y, dest_x + width - 1, dest_y + psf_getheight() - 1);
}

static union {
    struct {
        int red_field_pos, green_field_pos, blue_field_pos;
        int red_mask_size, green_mask_size, blue_mask_size;
    } rgb;
    struct {
        uint8_t *palette;
        int color_count;
    } indexed;
} s_colorinfo;

static void *s_fbbase;
static int s_fbpitch;

static uint32_t expand_5_to_8(uint32_t value) {
    return (value << 3U) | (value >> 2U);
}
static uint32_t make_native_color_rgb(FB_COLOR rgb) {
    uint32_t red = expand_5_to_8((rgb >> 10U) & 0x1fU);
    uint32_t green = expand_5_to_8((rgb >> 5U) & 0x1fU);
    uint32_t blue = expand_5_to_8(rgb & 0x1fU);
    uint32_t redshiftcount = 8 - s_colorinfo.rgb.red_mask_size;
    uint32_t greenshiftcount = 8 - s_colorinfo.rgb.green_mask_size;
    uint32_t blueshiftcount = 8 - s_colorinfo.rgb.blue_mask_size;
    uint8_t redfield_pos = s_colorinfo.rgb.red_field_pos;
    uint8_t greenfield_pos = s_colorinfo.rgb.green_field_pos;
    uint8_t bluefield_pos = s_colorinfo.rgb.blue_field_pos;
    return ((red) >> redshiftcount) << redfield_pos |
           ((green) >> greenshiftcount) << greenfield_pos |
           ((blue) >> blueshiftcount) << bluefield_pos;
}

static uint32_t make_native_color_indexed(FB_COLOR rgb) {
    static int s_lastavg = -1;
    static int s_lastcolor = -1;

    UINT red = (((uint32_t)rgb >> 10U) & 0x1fU) << 3U;
    UINT green = (((uint32_t)rgb >> 5) & 0x1fU) << 3U;
    UINT blue = (rgb & 0x1fU) << 3U;
    int avgcolor = (int)((red + green + blue) / 3);
    if (s_lastavg == avgcolor) {
        return s_lastcolor;
    }
    int mindiff = 0x7fff;
    int chosencolor = 0;
    for (int i = 0; i < s_colorinfo.indexed.color_count; i++) {
        size_t coloroffset = i * 3;
        int pred = s_colorinfo.indexed.palette[coloroffset];
        int pgreen = s_colorinfo.indexed.palette[coloroffset + 1];
        int pblue = s_colorinfo.indexed.palette[coloroffset + 2];
        int pavg = (pred + pgreen + pblue) / 3;
        int diff = pavg - avgcolor;
        if (diff < 0) {
            diff = -diff;
        }
        if (diff < mindiff) {
            mindiff = diff;
            chosencolor = i;
        }
        if (mindiff == 0) {
            break;
        }
    }
    s_lastavg = avgcolor;
    s_lastcolor = chosencolor;
    return chosencolor;
}

static uint32_t native_color_lut[32768];

static void init_native_color_lut(void) {
    for (size_t i = 0; i < sizeof(native_color_lut) / sizeof(*native_color_lut); i++) {
        native_color_lut[i] = make_native_color_rgb(i);
    }
}

static void update_null(void) {}

void (*fb_update)(void) = update_null;

void fb_init_secondary_backbuffer() {
#ifdef USE_TWO_STAGE_BACKBUFFER
    void *backbuffer2 = heap_alloc(s_fbpitch * s_height, 0);
    if (backbuffer2 != nullptr) {
        s_backbuffer2 = backbuffer2;
    } else {
        co_printf("fb: not enough memory to allocate s_backbuffer2(requires %d bytes - width: %d, pitch: %d, height: %d)\n",
                  s_fbpitch * s_height, s_width, s_fbpitch, s_height);
    }
#endif
}

#ifdef USE_TWO_STAGE_BACKBUFFER
static void flush_backbuffer2_damage() {
    if (s_fbbase == s_backbuffer2) {
        return;
    }
    int s_bytes_per_pixel = s_bpp == 15 ? 2 : (s_bpp / 8);
    if (s_bytes_per_pixel != 0 && (s_damage_first_x != 0 || s_damage_last_x != s_width - 1)) {
        size_t bytes_per_line = (size_t)(s_damage_last_x - s_damage_first_x + 1) * s_bytes_per_pixel;

        for (int y = s_damage_first_y; y <= s_damage_last_y; y++) {
            uint8_t *src = &((uint8_t *)s_backbuffer2)[y * s_fbpitch + s_damage_first_x * s_bytes_per_pixel];
            uint8_t *dest = &((uint8_t *)s_fbbase)[y * s_fbpitch + s_damage_first_x * s_bytes_per_pixel];

            if ((bytes_per_line % 4) == 0 && ((((uintptr_t)src | (uintptr_t)dest) & 3) == 0)) {
                vmemcpy32(dest, src, bytes_per_line / 4);
            } else {
                vmemcpy(dest, src, bytes_per_line);
            }
        }
        return;
    }

    uint8_t *src = &((uint8_t *)s_backbuffer2)[s_damage_first_y * s_fbpitch];
    uint8_t *dest = &((uint8_t *)s_fbbase)[s_damage_first_y * s_fbpitch];
    size_t size = (s_damage_last_y - s_damage_first_y + 1) * s_fbpitch;
    vmemcpy32(dest, src, size / 4);
}
static void flush_backbuffer2_full() {
    if (s_fbbase == s_backbuffer2) {
        return;
    }
    vmemcpy32(s_fbbase, s_backbuffer2, (s_fbpitch * s_height) / 4);
}
#endif

static void update32(void) {
    if ((s_backbuffer == nullptr) || (s_damage_first_y < 0)) {
        return;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    void *dest_fb = s_backbuffer2;
#else
    void *dest_fb = s_fbbase;
#endif
    if (CONFIG_SHOW_DAMAGE) {
        uint32_t *dest_line = &((uint32_t *)dest_fb)[s_damage_first_y * (s_fbpitch / 4)];
        for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
            uint32_t *dest_pixel = dest_line;
            for (int src_x = s_damage_first_x; src_x <= s_damage_last_x; src_x++, dest_pixel++) {
                *dest_pixel = 0x7f7f7f;
            }
            dest_line += s_fbpitch / 4;
        }
    }
    FB_COLOR *src_line = &s_backbuffer[s_damage_first_y * s_width + s_damage_first_x];
    uint32_t *dest_line = &((uint32_t *)dest_fb)[s_damage_first_y * (s_fbpitch / 4) + s_damage_first_x];
    int last_color = -1;
    uint32_t last_native_color = -1;
    for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
        FB_COLOR *src_pixel = src_line;
        uint32_t *dest_pixel = dest_line;
        for (int src_x = s_damage_first_x; src_x <= s_damage_last_x; src_x++, src_pixel++, dest_pixel++) {
            FB_COLOR color = *src_pixel;
            if (color == last_color) {
                *dest_pixel = last_native_color;
            } else {
                last_native_color = native_color_lut[color & 0x7fffU];
                last_color = color;
                *dest_pixel = last_native_color;
            }
        }
        src_line += s_width;
        dest_line += s_fbpitch / 4;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    flush_backbuffer2_damage();
#endif
    s_damage_first_y = -1;
    s_damage_last_y = -1;
    s_damage_first_x = -1;
    s_damage_last_x = -1;
}

static void update24(void) {
    if ((s_backbuffer == nullptr) || (s_damage_first_y < 0)) {
        return;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    void *dest_fb = s_backbuffer2;
#else
    void *dest_fb = s_fbbase;
#endif
    if (CONFIG_SHOW_DAMAGE) {
        uint8_t *dest_line = &((uint8_t *)dest_fb)[s_damage_first_y * s_fbpitch];
        for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
            uint8_t *dest_pixel = dest_line;
            for (int src_x = s_damage_first_x; src_x <= s_damage_last_x; src_x++, dest_pixel += 3) {
                dest_pixel[0] = 127;
                dest_pixel[1] = 127;
                dest_pixel[2] = 127;
            }
            dest_line += s_fbpitch;
        }
    }

    FB_COLOR *src_line = &s_backbuffer[s_damage_first_y * s_width + s_damage_first_x];
    uint8_t *dest_line = &((uint8_t *)dest_fb)[s_damage_first_y * s_fbpitch + (s_damage_first_x * 3)];
    // uint32_t last_color = -1;
    uint32_t last_native_color = -1;

    for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
        FB_COLOR *src_pixel = src_line;
        uint8_t *dest_pixel = dest_line;
        for (int src_x = s_damage_first_x; src_x <= s_damage_last_x; src_x++, src_pixel++, dest_pixel += 3) {
            uint32_t color = *src_pixel;
            // if (color == last_color) {
            //     dest_pixel[0] = last_native_color;
            //     dest_pixel[1] = last_native_color >> 8U;
            //     dest_pixel[2] = last_native_color >> 16U;
            // } else {
            // last_native_color =native_color_lut[color & 0x7fffU];
            last_native_color = native_color_lut[color & 0x7fffU];
            // last_color = color;
            dest_pixel[0] = last_native_color;
            dest_pixel[1] = last_native_color >> 8U;
            dest_pixel[2] = last_native_color >> 16U;
            // }
        }
        src_line += s_width;
        dest_line += s_fbpitch;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    flush_backbuffer2_damage();
#endif
    s_damage_first_y = -1;
    s_damage_last_y = -1;
    s_damage_first_x = -1;
    s_damage_last_x = -1;
}

static void update16(void) {
    if ((s_backbuffer == nullptr) || (s_damage_first_y < 0)) {
        return;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    void *dest_fb = s_backbuffer2;
#else
    void *dest_fb = s_fbbase;
#endif
    if (CONFIG_SHOW_DAMAGE) {
        uint16_t *dest_line = &((uint16_t *)dest_fb)[s_damage_first_y * (s_fbpitch / 2)];
        for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
            uint16_t *dest_pixel = dest_line;
            for (int src_x = 0; src_x <= s_width; src_x++, dest_pixel++) {
                dest_pixel[0] = 0x7f7f;
            }
            dest_line += s_fbpitch;
        }
    }

    FB_COLOR *src_line = &s_backbuffer[s_damage_first_y * s_width + s_damage_first_x];
    uint16_t *dest_line = &((uint16_t *)dest_fb)[s_damage_first_y * (s_fbpitch / 2) + s_damage_first_x];
    // int last_color = -1;
    uint32_t last_native_color = -1;

    for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
        FB_COLOR *src_pixel = src_line;
        uint16_t *dest_pixel = dest_line;
        for (int src_x = s_damage_first_x; src_x <= s_damage_last_x; src_x++, src_pixel++, dest_pixel++) {
            FB_COLOR color = *src_pixel;
            // if (color == last_color) {
            // *dest_pixel = last_native_color;
            // } else {
            last_native_color = native_color_lut[color & 0x7fffU];
            // last_color = color;
            *dest_pixel = last_native_color;
            // }
        }
        src_line += s_width;
        dest_line += s_fbpitch / 2;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    flush_backbuffer2_damage();
#endif
    s_damage_first_y = -1;
    s_damage_last_y = -1;
    s_damage_first_x = -1;
    s_damage_last_x = -1;
}

static void update8(void) {
    if ((s_backbuffer == nullptr) || (s_damage_first_y < 0)) {
        return;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    void *dest_fb = s_backbuffer2;
#else
    void *dest_fb = s_fbbase;
#endif
    FB_COLOR *src_line = &s_backbuffer[s_damage_first_y * s_width + s_damage_first_x];
    uint8_t *dest_line = &((uint8_t *)dest_fb)[s_damage_first_y * s_fbpitch + s_damage_first_x];
    int last_color = -1;
    uint32_t last_native_color = -1;

    if (CONFIG_SHOW_DAMAGE) {
        uint8_t *dest_line = &((uint8_t *)dest_fb)[s_damage_first_y * s_fbpitch];
        for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
            for (int x = 0; x < s_width; x++) {
                dest_line[x] = 7;
            }
            dest_line += s_fbpitch;
        }
    }

    for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
        FB_COLOR *src_pixel = src_line;
        uint8_t *dest_pixel = dest_line;
        for (int src_x = s_damage_first_x; src_x <= s_damage_last_x; src_x++, src_pixel++, dest_pixel++) {
            FB_COLOR color = *src_pixel;
            if (color == last_color) {
                *dest_pixel = last_native_color;
            } else {
                last_native_color = make_native_color_indexed(color);
                last_color = color;
                *dest_pixel = last_native_color;
            }
        }
        dest_line += s_fbpitch;
        src_line += s_width;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    flush_backbuffer2_damage();
#endif
    s_damage_first_y = -1;
    s_damage_last_y = -1;
    s_damage_first_x = -1;
    s_damage_last_x = -1;
}

static void update1(void) {
    if ((s_backbuffer == nullptr) || (s_damage_first_y < 0)) {
        return;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    void *dest_fb = s_backbuffer2;
#else
    void *dest_fb = s_fbbase;
#endif
    FB_COLOR *src_pixel = &s_backbuffer[s_damage_first_y * s_width];
    uint8_t *dest_line = &((uint8_t *)dest_fb)[s_damage_first_y * s_fbpitch];
    uint32_t last_color = -1;
    uint32_t last_native_color = -1;

    if (CONFIG_SHOW_DAMAGE) {
        uint8_t *dest_line = &((uint8_t *)dest_fb)[s_damage_first_y * s_fbpitch];
        for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
            for (int x = 0; x < s_width; x += 8) {
                dest_line[x / 8] = 0xff;
            }
            dest_line += s_fbpitch;
        }
    }

    for (int src_y = s_damage_first_y; src_y <= s_damage_last_y; src_y++) {
        uint8_t temppixeldata = 0;
        for (int x = 0; x < s_width; x++, src_pixel++) {
            uint32_t color = *src_pixel;
            uint32_t resultcolor;
            if (color == last_color) {
                resultcolor = last_native_color;
            } else {
                UINT red = ((color >> 10U) & 0x1fU) << 3U;
                UINT green = ((color >> 5U) & 0x1fU) << 3U;
                UINT blue = (color & 0x1fU) << 3U;
                UINT avg = (red + green + blue) / 3;
                last_native_color = 128 <= avg;
                last_color = color;
                resultcolor = last_native_color;
            }
            temppixeldata <<= 1U;
            if (resultcolor) {
                temppixeldata |= 1U;
            }
            if ((x + 1) % 8 == 0) {
                dest_line[x / 8] = temppixeldata;
                temppixeldata = 0;
            }
        }
        dest_line += s_fbpitch;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    flush_backbuffer2_damage();
#endif
    s_damage_first_y = -1;
    s_damage_last_y = -1;
}

void fb_scroll(int scrolllen) {
    assert(0 < scrolllen);
    if (s_backbuffer == nullptr) {
        return;
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    void *dest_fb = s_backbuffer2;
#else
    void *dest_fb = s_fbbase;
#endif
    {
        uint8_t *src_line = &((uint8_t *)dest_fb)[s_fbpitch * scrolllen];
        uint8_t *dest_line = dest_fb;
        for (int y = 0; y < s_height - scrolllen; y++, dest_line += s_fbpitch, src_line += s_fbpitch) {
            vmemcpy32(dest_line, src_line, s_fbpitch / 4);
        }
    }
    {
        uint16_t *src_line = &s_backbuffer[s_width * scrolllen];
        uint16_t *dest_line = s_backbuffer;
        for (int y = 0; y < s_height - scrolllen; y++, dest_line += s_width, src_line += s_width) {
            vmemcpy32(dest_line, src_line, (s_width * sizeof(*dest_line)) / 4);
        }
    }
#ifdef USE_TWO_STAGE_BACKBUFFER
    flush_backbuffer2_full();
#endif
}

int fb_get_width(void) {
    return s_width;
}

int fb_get_height(void) {
    return s_height;
}

void fb_init_rgb(
    int red_field_pos,
    int red_mask_size,
    int green_field_pos,
    int green_mask_size,
    int blue_field_pos,
    int blue_mask_size,
    PHYSPTR framebuffer_base,
    int width,
    int height,
    int pitch,
    int bpp) {
    s_bpp = bpp;
    s_colorinfo.rgb.red_field_pos = red_field_pos;
    s_colorinfo.rgb.green_field_pos = green_field_pos;
    s_colorinfo.rgb.blue_field_pos = blue_field_pos;
    s_colorinfo.rgb.red_mask_size = red_mask_size;
    s_colorinfo.rgb.green_mask_size = green_mask_size;
    s_colorinfo.rgb.blue_mask_size = blue_mask_size;
    init_native_color_lut();
    s_width = width;
    s_height = height;
    s_fbpitch = pitch;
    s_backbuffer = heap_alloc(width * height * sizeof(*s_backbuffer), 0);
    if (s_backbuffer == nullptr) {
        co_printf("fb: not enough memory to allocate buffer\n");
        goto fail;
    }
    switch (bpp) {
    case 32:
        fb_update = update32;
        break;
    case 24:
        fb_update = update24;
        break;
    case 16:
    case 15:
        fb_update = update16;
        break;
    default:
        co_printf("fb: unsupported rgb bpp %dbpp\n", bpp);
        goto fail;
    }
    s_fbbase = vmm_ezmap(framebuffer_base, pitch * height);
#ifdef USE_TWO_STAGE_BACKBUFFER
    s_backbuffer2 = s_fbbase;
#endif
    co_printf("fb: rgb %dx%d %dbpp video\n", width, height, bpp);
    fb_update();
    psf_init();
    fbtty_init();
    return;
fail:
    heap_free(s_backbuffer);
}

void fb_init_indexed(uint8_t *palette, int color_count, PHYSPTR framebuffer_base, int width, int height, int pitch, int bpp) {
    s_bpp = bpp;
    s_colorinfo.indexed.palette = palette;
    s_colorinfo.indexed.color_count = color_count;
    s_width = width;
    s_height = height;
    s_fbpitch = pitch;
    s_backbuffer = heap_alloc(width * height * sizeof(*s_backbuffer), 0);
    if (s_backbuffer == nullptr) {
        co_printf("fb: not enough memory to allocate s_backbuffer\n");
        goto fail;
    }
    switch (bpp) {
    case 8:
        fb_update = update8;
        break;
    case 1:
        assert((width % 8) == 0);
        fb_update = update1;
        break;
    default:
        co_printf("fb: unsupported indexed bpp %dbpp\n", bpp);
        goto fail;
    }
    s_fbbase = vmm_ezmap(framebuffer_base, pitch * height);
#ifdef USE_TWO_STAGE_BACKBUFFER
    s_backbuffer2 = s_fbbase;
#endif
    co_printf("fb: %u-color indexed %dx%d %dbpp video\n", color_count, width, height, bpp);

    /* Make sure we can safely use MemCopy32 */
    assert(s_fbpitch % 4 == 0);
    assert((s_width * sizeof(*s_backbuffer)) % 4 == 0);

    fb_update();
    psf_init();
    fbtty_init();
    return;
fail:
    heap_free(s_backbuffer);
}
