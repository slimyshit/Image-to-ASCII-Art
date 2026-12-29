#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "stb_image.h"
#include "stb_image_write.h"
#include "stb_truetype.h"
#include "common.h"



#include <time.h>

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

#define TIME_CALL(label, expr) do {        \
    double _t0 = now_ms();                \
    expr;                                 \
    printf("%-22s %.3f ms\n", label, now_ms() - _t0); \
} while (0)



#define SUCCESS 0

char *path;

int height, width;
int image_section_x, image_section_y;

AsciiCell *ascii_sequence;
unsigned char *image = NULL;
int histogram[100] = {0};
double min_lum = 255.0;
double max_lum = 0.0;
double total_lum = 0.0;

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

void convert_to_ascii(){
    image_section_x = (width < 300) ? width : 300;
    image_section_y = (int)round(image_section_x * ((double)height/width) * ((double)advance_px/lineHeight));

    ascii_sequence = malloc((size_t)image_section_x * image_section_y * sizeof(AsciiCell));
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
                    //red += srgb_to_linear(image[index]);
                    //green += srgb_to_linear(image[index + 1]);
                    //blue += srgb_to_linear(image[index + 2]);
                    red   += (double)linear_light[image[index + 0]];
                    green += (double)linear_light[image[index + 1]];
                    blue  += (double)linear_light[image[index + 2]];
                }
            }
            
            if (count == 0) {
                int centre_x = (int)((col + 0.5) * pixels_in_each_section_x);
                int centre_y = (int)((row + 0.5) * pixels_in_each_section_y);
                if (centre_x >= width) centre_x = width - 1;
                if (centre_y >= height) centre_y = height - 1;


                int index = (centre_y * width + centre_x) * 3;
                //red += srgb_to_linear(image[index]);
                //green += srgb_to_linear(image[index + 1]);
                //blue += srgb_to_linear(image[index + 2]);
                red   += (double)linear_light[image[index + 0]];
                green += (double)linear_light[image[index + 1]];
                blue  += (double)linear_light[image[index + 2]];
                
                count = 1;
            }


            double avg_r = red/count;
            double avg_g = green/count;
            double avg_b = blue/count;

            // Calculate perceived luminance from the cell's average RGB
            double lum = linear_to_srgb((0.2126 * avg_r) + (0.7152 * avg_g) + (0.0722 * avg_b));
            //double lum = linear_to_srgb((avg_r + avg_g + avg_b) / 3.0);
            if (lum < min_lum) min_lum = lum;
            if (lum > max_lum) max_lum = lum;

            total_lum += lum;
            int map_idx = (int)llround((lum * (ramp_size - 1)) / 255.0);
            histogram[map_idx]++;
            
            AsciiCell *cell = &ascii_sequence[(row * image_section_x) + col];
            cell->char_indx = (uint8_t)map_idx;
            cell->r = (uint8_t)linear_to_srgb(avg_r);
            cell->g = (uint8_t)linear_to_srgb(avg_g);
            cell->b = (uint8_t)linear_to_srgb(avg_b);
        }
    }
    stbi_image_free(image);
}

void convert_to_image(uint8_t *ascii_image, int output_height, int output_width){
    for(int x = 0; x < output_height; x++){
        for(int y = 0; y < output_width; y++){
            int idkx = (x * output_width + y) * 3;
            ascii_image[idkx + 0] = (uint8_t)0;//7
            ascii_image[idkx + 1] = (uint8_t)0;//18
            ascii_image[idkx + 2] = (uint8_t)0;//15
        }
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

            int clamp_y = g.bitmap_height;
            int clamp_x = g.bitmap_width;

            if (glyph_x + g.bitmap_width > output_width) clamp_x = output_width - glyph_x;
            if (glyph_y + g.bitmap_height > output_height) clamp_y = output_height - glyph_y;

            for (int y = 0; y < clamp_y; y++) {
                for (int x = 0; x < clamp_x; x++) {
                    int dest_x = glyph_x + x;
                    int dest_y = glyph_y + y;
                        
                    int image_index = (dest_y * output_width + dest_x) * 3;

                    uint8_t pixel_color = g.bitmap[y * g.bitmap_width + x];
                    if (pixel_color == 0) continue;

                    float alpha = (float)pixel_color / 255;

                    ascii_image[image_index + 0] = (uint8_t) (cell.r * alpha);
                    ascii_image[image_index + 1] = (uint8_t) (cell.g * alpha);
                    ascii_image[image_index + 2] = (uint8_t) (cell.b * alpha);
                }
            }
        }
        baseline += lineHeight;
        pos_x = 0;
    }
}

/*int CPU(char *source){  
    path = source;

    int status = load_image(&image, path, &width, &height);
    if (status != SUCCESS){
        printf("Failed to load image\n");
        return 1;
    }

    status = load_font(&font, &font_buffer);
    if (status != SUCCESS){
        printf("Failed to load font\n");
        return 1;
    }

    get_font_dimensions(font, &baseline, &lineHeight, &advance_px, &scale);

    // caches bitmaps of ascii character ramp
    cache_ramp(ramp, &cache, font, scale);
    cache_srgb_to_linear();
    //image to ascii
    convert_to_ascii();


    // get output image width and height.
    int output_height = (int)round(lineHeight * image_section_y);
    int output_width = (int)round(advance_px * image_section_x);

    //allocate memory for new image/ ascii image
    uint8_t *ascii_image = malloc((size_t)output_height * output_width * 3 * sizeof(uint8_t));
    if (ascii_image == NULL) {
        printf("Failed to create ascii image");
        return 1;
    }   

    //ascii to image
    convert_to_image(ascii_image, output_height, output_width);
    const char *new_path = get_new_path(path);
    //save
    write_in_txt(ramp, ascii_sequence, image_section_x, image_section_y);
    save_as_png(new_path, output_width, output_height, ascii_image);

    //free memory
    free_cache(cache, ramp_size);
    free(ascii_sequence);
    free(ascii_image);
    free(font_buffer);
    free((char *)new_path);
    free(linear_light);
    return 0;
}*/

int CPU(char *source) {
    path = source;
    ramp_size = strlen(ramp);
    int status;
    TIME_CALL("load_image",         status = load_image(&image, path, &width, &height));
    if (status != SUCCESS) { printf("Failed to load image"); return 1; }

    TIME_CALL("load_font",          status = load_font(&font, &font_buffer));
    if (status != SUCCESS) { printf("Failed to load font"); return 1; }

    TIME_CALL("get_font_dimensions", get_font_dimensions(font, &baseline, &lineHeight, &advance_px, &scale));
    TIME_CALL("cache_ramp",         cache_ramp(ramp, &cache, font, scale));

    cache_srgb_to_linear();
    TIME_CALL("convert_to_ascii",   convert_to_ascii());

    int output_height = (int)round(lineHeight * image_section_y);
    int output_width  = (int)round(advance_px * image_section_x);

    uint8_t *ascii_image = malloc((size_t)output_height * output_width * 3 * sizeof(uint8_t));
    if (ascii_image == NULL) { printf("Failed to create ascii image"); return 1; }

    TIME_CALL("convert_to_image",   convert_to_image(ascii_image, output_height, output_width));

    const char *new_path;
    TIME_CALL("get_new_path",       new_path = get_new_path(path));
    TIME_CALL("write_in_txt",       write_in_txt(ramp, ascii_sequence, image_section_x, image_section_y));
    TIME_CALL("save_as_png",        save_as_png(new_path, output_width, output_height, ascii_image));

    TIME_CALL("free_cache",         free_cache(cache, ramp_size));
    free(ascii_sequence);
    free(ascii_image);
    free(font_buffer);
    free((char *)new_path);

    for (int i = 0; i < ramp_size; i++) {
        printf("%c: %d\n", ramp[i], histogram[i]);
    }
    printf("Minimum luminance: %.2f\n", min_lum);
    printf("Maximum luminance: %.2f\n", max_lum);
    printf("Average luminance: %.2f\n",
       total_lum / (image_section_x * image_section_y));
    return 0;
}
