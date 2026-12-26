typedef struct{
    uchar char_indx;
    uchar r;
    uchar g;
    uchar b;
} AsciiCell;

typedef struct{
    int bitmap_offset;
    int bitmap_width;
    int bitmap_height;
    int x_offset;
    int y_offset;
}GpuGlyphMeta;

float srgb_to_linear(uchar value) {
    float c = value / 255.0f;
    if (c <= 0.04045f) return c / 12.92f;
    return pow((c + 0.055f) / 1.055f, 2.4f);
}

float linear_to_srgb(float value) {
    value = clamp(value, 0.0f, 1.0f);
    float c = (value <= 0.0031308f)
        ? (12.92f * value)
        : (1.055f * pow(value, 1.0f / 2.4f) - 0.055f);
    
    return round(c * 255.0);
}

__kernel void grayscale(__global const unsigned char *image, __global AsciiCell *output, const int width,
     const int height, const int sections_x, const int sections_y, const int ramp_size
)
{
    int section_x = get_global_id(0);
    int section_y = get_global_id(1);

    if (section_x >= sections_x || section_y >= sections_y || ramp_size <= 0) return;

    float pixels_in_section_x = (float)width/(float)sections_x;
    float pixels_in_section_y = (float)height/(float)sections_y;

    int start_x = clamp((int)((section_x + 0.25f) * pixels_in_section_x), 0, width);
    int end_x   = clamp((int)((section_x + 0.75f) * pixels_in_section_x),  0, width);
    int start_y = clamp((int)((section_y + 0.25f) * pixels_in_section_y), 0, height);
    int end_y   = clamp((int)((section_y + 0.75f) * pixels_in_section_y),  0, height);
    
    float red = 0;
    float green = 0;
    float blue = 0; 
    int count = 0;

    for (int y = start_y; y < end_y && y < height; y++){
        for (int x = start_x; x < end_x && x < width; x++, count++){

            int index = ((y * width) + x) * 3;

            red += srgb_to_linear(image[index + 0]);
            green += srgb_to_linear(image[index + 1]);
            blue += srgb_to_linear(image[index + 2]);
        }
    }

    if (count == 0){
        int start_x = clamp((int)((section_x + 0.5f) * pixels_in_section_x), 0, width - 1);
        int start_y = clamp((int)((section_y + 0.5f) * pixels_in_section_y), 0, height - 1);

        int index = ((start_y * width) + start_x) * 3;

        red = srgb_to_linear(image[index + 0]);
        green = srgb_to_linear(image[index + 1]);
        blue = srgb_to_linear(image[index + 2]);

        count = 1;
    }

    float avg_r = red/count;
    float avg_g = green/count;
    float avg_b = blue/count;

    float avg_lum = linear_to_srgb((avg_r + avg_g + avg_b) / 3.0f);

    int ramp_index;

    if (avg_lum < 10){
        ramp_index = 0;
    }
    else{
        ramp_index = round((avg_lum * (ramp_size - 1) / 256.0f));
    }
    ramp_index = clamp(ramp_index, 0, ramp_size - 1);
    
    __global AsciiCell *cell = &output[(section_y * sections_x) + section_x];
    cell->char_indx = ramp_index;
    cell->r = (uchar)linear_to_srgb(avg_r);
    cell->g = (uchar)linear_to_srgb(avg_g);
    cell->b = (uchar)linear_to_srgb(avg_b);
}

__kernel void ascii_to_image(__global AsciiCell *ascii_sequence, __global uchar *output, __global GpuGlyphMeta *cache_meta,
      __global uchar *cache, const int sections_x, const int sections_y, const int advance_px,
      const int lineHeight, const int baseline, const int output_width, const int output_height)
{
    int pixels_x = get_global_id(0);
    int pixels_y = get_global_id(1);

    if (pixels_x >= output_width || pixels_y >= output_height) return;

    ulong image_indx = ((ulong)pixels_y * (ulong)output_width + (ulong)pixels_x) * 3UL;

    float r = 7.0f;
    float g_col = 18.0f;
    float b = 15.0f;

    int horizontal_section = pixels_x / advance_px;
    int vertical_section   = pixels_y / lineHeight;

    for (int ny = vertical_section - 1; ny <= vertical_section + 1; ny++) {
        if (ny < 0 || ny >= sections_y) continue;
        for (int nx = horizontal_section - 1; nx <= horizontal_section + 1; nx++) {
            if (nx < 0 || nx >= sections_x) continue;

            AsciiCell cell = ascii_sequence[(ulong)ny * (ulong)sections_x + (ulong)nx];
            GpuGlyphMeta g = cache_meta[cell.char_indx];

            int bitmap_indx_x = pixels_x - (nx * advance_px) - g.x_offset;
            int bitmap_indx_y = pixels_y - (ny * lineHeight + baseline) - g.y_offset;

            if (bitmap_indx_x < 0 || bitmap_indx_x >= g.bitmap_width ||
                bitmap_indx_y < 0 || bitmap_indx_y >= g.bitmap_height)
                continue;

            ulong cache_idx = (ulong)g.bitmap_offset + (ulong)bitmap_indx_y * (ulong)g.bitmap_width + (ulong)bitmap_indx_x;
            uchar pixel_color = cache[cache_idx];
            if (pixel_color == 0) continue;

            float alpha = (float)pixel_color / 255.0f;
            r     = (cell.r * alpha) + (r     * (1.0f - alpha));
            g_col = (cell.g * alpha) + (g_col * (1.0f - alpha));
            b     = (cell.b * alpha) + (b     * (1.0f - alpha));
        }
    }

    output[image_indx + 0] = (uchar)clamp(r     + 0.5f, 0.0f, 255.0f);
    output[image_indx + 1] = (uchar)clamp(g_col + 0.5f, 0.0f, 255.0f);
    output[image_indx + 2] = (uchar)clamp(b     + 0.5f, 0.0f, 255.0f);
}