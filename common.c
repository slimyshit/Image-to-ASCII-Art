#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include "common.h"

stbtt_fontinfo font;
unsigned char *font_buffer = NULL;
int baseline = 0;
int lineHeight = 0;
int advance_px = 0;
float scale = 0.0f;

char *ramp = " .'`^\",:;Il!i><~+_-?][}{1)(|\\/tfjrxnuvczXYUJCLQ0OZmwqpdbkhao*#MW&8%B@$";
int ramp_size = 70;

CachedGlyph *cache = NULL;

int load_image(unsigned char **destination, char *path, int *width, int *height){
    int channels;
    *destination = stbi_load(path, width, height, &channels, 3);
    if (*destination == NULL) {
        printf("Error: %s\n", stbi_failure_reason());
        return 1;
    }
    return 0;
}

int load_font(stbtt_fontinfo *font, unsigned char **font_buffer){
        // Load font file
    FILE *font_file = fopen("/usr/share/fonts/dejavu-sans-mono-fonts/DejaVuSansMono-Bold.ttf", "rb");

    if (!font_file) {
        perror("Font");
        return 1;
    }

    fseek(font_file, 0, SEEK_END);
    long font_size = ftell(font_file);
    rewind(font_file);

    if (font_size <= 0) {
        fclose(font_file);
        return 1;
    }

    *font_buffer = malloc(font_size);

    if (!font_buffer) {
        fclose(font_file);
        return 1;
    }
    if (fread(*font_buffer, 1, font_size, font_file) != (size_t)font_size) {
        free(*font_buffer);
        fclose(font_file);
        return 1;
    }
    fclose(font_file);

    int font_offset = stbtt_GetFontOffsetForIndex(*font_buffer, 0); //find where the font data starts

    if (font_offset < 0 || !stbtt_InitFont(font, *font_buffer, font_offset)) { 
        free(*font_buffer);
        return 1;
    }
    return 0;
}

void get_font_dimensions(stbtt_fontinfo font, int *baseline, int *lineHeight, int *advance_px, float *scale){
    //ascent represents distance form the baseline above, and descent represents distance below. line gap represents the additional distance between two lines.
    int ascent, descent, lineGap;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &lineGap);

    *scale = stbtt_ScaleForPixelHeight(&font, 32);
    *baseline = (int)round(ascent * (*scale));
    *lineHeight = (int)round((ascent - descent) * (*scale));

    int advance, leftBearing;
    stbtt_GetCodepointHMetrics(&font, '@', &advance, &leftBearing);
    *advance_px = (int)round(advance * (*scale));
}

void cache_ramp(const char *ramp, CachedGlyph **destination, stbtt_fontinfo font, float scale){
    // caches the glyphs of ramp/ascii_map
    CachedGlyph *cache = calloc(strlen(ramp), sizeof(CachedGlyph));

    if (cache == NULL){
        return;
    }

    for (size_t m = 0; m < strlen(ramp); m++) {
        cache[m].bitmap = stbtt_GetCodepointBitmap( &font, scale, scale, (unsigned char)ramp[m], &cache[m].bitmap_width, &cache[m].bitmap_height, &cache[m].x_offset, &cache[m].y_offset);
    }
    *destination = cache;
}

char *get_new_path(const char *path)
{
    const char *forward = strrchr(path, '/');
    const char *backward = strrchr(path, '\\');

    const char *separator = forward;

    if (backward != NULL && (separator == NULL || backward > separator))
        separator = backward;

    size_t directory_length = separator ? (size_t)(separator - path) + 1 : 0;

    size_t allocation_size = directory_length + 64;
    char *new_path = malloc(allocation_size);

    if (new_path == NULL)
        return NULL;

    unsigned int counter = 1;

    while (1)
    {
        snprintf(new_path, allocation_size,
                 "%.*simagetoascii%u.png",
                 (int)directory_length, path, counter);

        FILE *file = fopen(new_path, "rb");

        if (file == NULL)
            break;

        fclose(file);
        counter++;
    }

    return new_path;
}

void free_cache(CachedGlyph *Source, int ramp_size){
    //Free cached bitmaps
    for (int m = 0; m < ramp_size; m++) {
        if (Source[m].bitmap != NULL) {
            stbtt_FreeBitmap(Source[m].bitmap, NULL);
        }
    }
}

int write_in_txt(char *ramp, AsciiCell *ascii_sequence, int image_section_x, int image_section_y){
    FILE *fp = fopen("idk.txt", "w");
    if (!fp) {
        printf("Failed to open file");
        return 1;
    }

    for (int y = 0; y < image_section_y; y++) {
        for (int x = 0; x < image_section_x; x++) {
            int ramp_idx = ascii_sequence[y * image_section_x + x].char_indx;
            fputc(ramp[ramp_idx], fp);
        }
        fputc('\n', fp);
    }
    fclose(fp);
    return 0;
}

void save_as_png(char const *path, int w, int h, uint8_t *image){
    stbi_write_png(path, w, h, 3, image, w * 3);
}