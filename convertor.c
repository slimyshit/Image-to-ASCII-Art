#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"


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

char *newpath;
const char *path;
const char ascii_map[] = " .'`^\",:;Il!i><~+_-?][}{1)(|\\/tfjrxnuvczXYUJCLQ0OZmwqpdbkhao*#MW&8%B@$";

AsciiCell *ascii_sequence;

int height, width, image_section_x, image_section_y;

unsigned char *font_buffer;

// Initialize font struct variables for dimensions
stbtt_fontinfo font;
int ascent, descent, lineGap, advance, leftBearing, baseline, lineHeight, advance_px;
float scale;

int invert = 0;
int background = 25;
int idk = -1;
int map_size;


double srgb_to_linear(unsigned char value)
{
    double c = value / 255.0;

    if (c <= 0.04045)
        return c / 12.92;

    return pow((c + 0.055) / 1.055, 2.4);
}

double linear_to_srgb(double value)
{
    if (value < 0.0) value = 0.0;
    if (value > 1.0) value = 1.0;

    double c;

    if (value <= 0.0031308)
        c = 12.92 * value;
    else
        c = 1.055 * pow(value, 1.0 / 2.4) - 0.055;

    return round(c * 255.0);
}

char* get_path(){
    int capacity = 16;
    int length = 0;
    int c;

    char *string = malloc(capacity + 1);

    if(string == NULL){
        printf("Memory allocation failed");
        return NULL;
    }

    while((c = getchar()) != '\n' && c != EOF){

        if(length >= capacity){
            capacity *= 2;
            char *temp = realloc(string, capacity + 1);
            if(temp == NULL)
            {
                free(string);
                printf("Memory reallocation failed");
                return NULL;
            }
            string = temp;
        }

        string[length++] = (char)c;
    }
    string[length] = '\0';
    return string;
}

void convert_to_ascii(){
    int channels, average;

    unsigned char *image = stbi_load(path, &width, &height, &channels, 3);
    if (image == NULL) {
        printf("Error: %s\n", stbi_failure_reason());
        return;
    }

    image_section_x = (width < 180) ? width : 180;
    image_section_y = (int)round(image_section_x * ((double)height/width) * ((double)advance_px/lineHeight));

    ascii_sequence = calloc((size_t)image_section_x * image_section_y, sizeof(AsciiCell));
    if (ascii_sequence == NULL){
        stbi_image_free(image);
        return;
    }
    double pixels_in_each_section_x = (double)width / image_section_x;
    double pixels_in_each_section_y = (double)height / image_section_y;

    //converts image to grayscale and then to ascii character using brightess map set by the user or me :)
    for (int row = 0; row < image_section_y; row++) {

        int y0 = (int)((row + 0.25) * pixels_in_each_section_y);
        int y1 = (int)((row + 0.75) * pixels_in_each_section_y);

        for (int col = 0; col < image_section_x; col++) {
            
            int x0 = (int)((col + 0.25) * pixels_in_each_section_x);
            int x1 = (int)((col + 0.75) * pixels_in_each_section_x);

            double red = 0;
            double green = 0;
            double blue = 0;
            int count = 0;

            for (int j = y0; j < y1 && j < height; j++) {
                for (int k = x0; k < x1 && k < width; k++, count++) {
                    int index = (j * width + k) * 3;
                    red += srgb_to_linear(image[index]);
                    green += srgb_to_linear(image[index + 1]);
                    blue += srgb_to_linear(image[index + 2]);
                }
            }
            
            if (count == 0) {
                int cx = (int)((col + 0.5) * pixels_in_each_section_x);
                int cy = (int)((row + 0.5) * pixels_in_each_section_y);
                if (cx >= width) cx = width - 1;
                if (cy >= height) cy = height - 1;


                int index = (y0 * width + x0) * 3;
                red += srgb_to_linear(image[index]);
                green += srgb_to_linear(image[index + 1]);
                blue += srgb_to_linear(image[index + 2]);
                count = 1;
            }


            double avg_r = red/count;
            double avg_g = green/count;
            double avg_b = blue/count;

            // Calculate perceived luminance from the cell's average RGB
            //double lum = linear_to_srgb(((2126 * avg_r) + (7152 * avg_g) + (722 * avg_b)) / 10000);
            double lum = linear_to_srgb((avg_r + avg_g + avg_b) / 3.0);
            int map_idx;
            if (lum < 20){
                map_idx = 0;
            }
            else {
                map_idx = round((lum * (map_size - 1)) / 256);
            }
            
            AsciiCell *cell = &ascii_sequence[(row * image_section_x) + col];
            cell->char_indx = (uint8_t)map_idx;
            cell->r = (uint8_t)linear_to_srgb(avg_r);
            cell->g = (uint8_t)linear_to_srgb(avg_g);
            cell->b = (uint8_t)linear_to_srgb(avg_b);
        }
    }

    //remove the name of image from the original image path and add /grayscale.format at the end
    newpath = malloc(strlen(path) + strlen("/v2.png") + 1);
    strcpy(newpath, path);
    char *pos = strrchr(newpath, '/');
    if (pos != NULL){
        *pos = '\0';
        strcat(newpath, "/v2.png");
    }
    else{
        strcat(newpath, "v2.png");
    }
    
    FILE *fp = fopen("idk.txt", "w");
    if (!fp) {
        perror("Failed to open file");
        return;
    }

    for (int y = 0; y < image_section_y; y++) {
        for (int x = 0; x < image_section_x; x++) {
            int ramp_idx = ascii_sequence[y * image_section_x + x].char_indx;
            fputc(ascii_map[ramp_idx], fp);
        }
        fputc('\n', fp);
    }

    fclose(fp);
    
    stbi_image_free(image);
}

void convert_to_image(void){
    int output_height = (int)ceilf(lineHeight * image_section_y);
    int output_width = (int)ceilf(advance_px * image_section_x);

    //allocate memory for new image/ ascii image
    uint8_t *ascii_image = calloc((size_t)output_height * output_width * 3, sizeof(uint8_t));
    if (ascii_image == NULL) {
        perror("calloc");
        free(font_buffer);
        return;
    }
    //memset(ascii_image, background, (size_t)output_height * output_width * 3);

    for(int x = 0; x < output_height; x++){
        for(int y = 0; y < output_width; y++){
            int idkx = (x * output_width + y) * 3;
            ascii_image[idkx] = (uint8_t)7;
            ascii_image[idkx + 1] = (uint8_t)18;
            ascii_image[idkx + 2] = (uint8_t)15;
        }
    }

    // caches the glyphs of ramp/ascii_map
    CachedGlyph cache[strlen(ascii_map) - 1];
    for (int m = 0; m < map_size; m++) {
        cache[m].bitmap = stbtt_GetCodepointBitmap( &font, scale, scale, (unsigned char)ascii_map[m], &cache[m].bitmap_width, &cache[m].bitmap_height, &cache[m].x_offset, &cache[m].y_offset);
    }


    //loop through the ascii sequence , create an image with rendered glyphs of those ascii characters.
    int pos_x = 0;
    for (int i = 0; i < image_section_y; i++) {
        for (int j = 0; j < image_section_x; j++, pos_x += advance_px) {
            AsciiCell cell = ascii_sequence[i * image_section_x + j];
            CachedGlyph g = cache[cell.char_indx];
            
            if (g.bitmap == NULL || g.bitmap_width == 0 || g.bitmap_height == 0) continue;

            int glyph_x = pos_x + g.x_offset;
            int glyph_y = baseline + g.y_offset;

            for (int y = 0; y < g.bitmap_height; y++) {
                for (int x = 0; x < g.bitmap_width; x++) {
                    int dest_x = glyph_x + x;
                    int dest_y = glyph_y + y;
                    if (dest_x >= 0 && dest_x < output_width && dest_y >= 0 && dest_y < output_height) {
                        int image_index = (dest_y * output_width + dest_x) * 3;
                        uint8_t pixel_color = g.bitmap[y * g.bitmap_width + x];
                        if (pixel_color == 0) continue;

                        ascii_image[image_index + 0] = (uint8_t) ((cell.r * pixel_color) / 255);
                        ascii_image[image_index + 1] = (uint8_t) ((cell.g * pixel_color) / 255);
                        ascii_image[image_index + 2] = (uint8_t) ((cell.b * pixel_color) / 255);
                    }
                }
            }
        }
        baseline += lineHeight;
        pos_x = 0;
    }

    //Free cached bitmaps
    for (int m = 0; m < map_size; m++) {
        if (cache[m].bitmap != NULL) {
            stbtt_FreeBitmap(cache[m].bitmap, NULL);
        }
    }

    // save the new image in newpath.
    //stbi_write_jpg(newpath, output_width, output_height, 3, ascii_image, 95);
    stbi_write_png(newpath, output_width, output_height, 3, ascii_image, output_width * 3);
    free(font_buffer);
    free(ascii_image);
}

void load_font(){
        // Load font file
    FILE *font_file = fopen("/usr/share/fonts/dejavu-sans-mono-fonts/DejaVuSansMono-Bold.ttf", "rb");

    if (!font_file) {
        perror("Font");
        return;
    }

    fseek(font_file, 0, SEEK_END);
    long font_size = ftell(font_file);
    rewind(font_file);

    if (font_size <= 0) {
        fclose(font_file);
        return;
    }

    font_buffer = malloc(font_size);

    if (!font_buffer) {
        fclose(font_file);
        return;
    }
    if (fread(font_buffer, 1, font_size, font_file) != (size_t)font_size) {
        free(font_buffer);
        fclose(font_file);
        return;
    }
    fclose(font_file);

    int font_offset = stbtt_GetFontOffsetForIndex(font_buffer, 0); //find where the font data starts

    if (font_offset < 0 || !stbtt_InitFont(&font, font_buffer, font_offset)) { 
        free(font_buffer);
        return;
    }
}

void get_font_dimensions(){
    //ascent represents distance form the baseline above, and descent represents distance below. line gap represents the additional distance between two lines.
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &lineGap);

    scale = stbtt_ScaleForPixelHeight(&font, 32);
    baseline = (int)round(ascent * scale);
    lineHeight = (int)round((ascent - descent) * scale);

    stbtt_GetCodepointHMetrics(&font, '@', &advance, &leftBearing);
    advance_px = (int)round(advance * scale);
}

int main(){
    path = get_path();
    load_font();
    get_font_dimensions();
    map_size = strlen(ascii_map);
    convert_to_ascii();
    convert_to_image();
    free(newpath);
    free(ascii_sequence);
    free((void *)path);
    return 0;
}   
