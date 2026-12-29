#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>

typedef struct{
    unsigned char *bitmap;
    int bitmap_width;
    int bitmap_height;
    int x_offset;
    int y_offset;
} CachedGlyph;

typedef struct{
    uint8_t char_indx;
    uint8_t r;
    uint8_t g;
    uint8_t b;
} AsciiCell;

extern stbtt_fontinfo font;
extern unsigned char *font_buffer;
extern int baseline, lineHeight, advance_px;
extern float scale;
extern char *ramp;
extern int ramp_size;
extern float *linear_light;
extern CachedGlyph *cache;


int load_image(unsigned char **destination, char *path, int *width, int *height);
int load_font(stbtt_fontinfo *font, unsigned char **font_buffer);
void get_font_dimensions(stbtt_fontinfo font, int *baseline, int *lineHeight, int *advance_px, float *scale);
int cache_ramp(const char *ramp, CachedGlyph **destination, stbtt_fontinfo font, float scale);
int cache_srgb_to_linear();
char *get_new_path(const char *path);
void free_cache(CachedGlyph *Source, int ramp_size);
int write_in_txt(char *ramp, AsciiCell *ascii_sequence, int image_section_x, int image_section_y);
void save_as_png(char const *path, int w, int h, uint8_t *image);

#endif