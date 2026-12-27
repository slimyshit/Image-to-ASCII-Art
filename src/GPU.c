#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <CL/cl.h>
#include "stb_image.h"
#include "stb_truetype.h"
#include "stb_image_write.h"
#include "common.h"

#define SUCCESS 0

typedef struct{
    int bitmap_offset;
    int bitmap_width;
    int bitmap_height;
    int x_offset;
    int y_offset;
}GpuGlyphCache;

cl_context context;
cl_command_queue command_queue;

cl_device_id *devices = NULL;
cl_uint device_count;

cl_mem original_image;
cl_mem ascii_map;
cl_mem output_image;
cl_mem bitmap_meta;
cl_mem bitmap;

cl_program program;

cl_kernel kernel;

size_t work_items_size[2] = {0, 0};

char *kernel_code = NULL;

int image_horizontal_sections;
int image_vertical_sections;

int image_width, image_height;

size_t image_size;

uint8_t *final_image;
AsciiCell *sequence;

int output_height;
int output_width; 


int Initialize_OpenCL(){
    cl_uint platform_count;
    cl_int status;
    if ((clGetPlatformIDs(0, NULL, &platform_count)) != CL_SUCCESS || platform_count == 0){
        printf("No platform available\n");
        return 1;
    }

    cl_platform_id platforms[platform_count];
    if ((clGetPlatformIDs(platform_count, platforms, NULL)) != CL_SUCCESS){
        printf("Couldn't get platform names\n");
        return 1;
    }

    cl_platform_id chosen_platform = NULL;

    for (int i = 0; i < (int)platform_count; i++){
        cl_int status = clGetDeviceIDs(platforms[i], CL_DEVICE_TYPE_GPU, 0, NULL, &device_count);

        if (status != CL_SUCCESS || device_count == 0) continue;

        devices = malloc(sizeof(cl_device_id) * device_count);
        if(devices == NULL) {
            printf("Failed to allocate memory for devices in Initialize_OpenCL\n");
            return 1;
        }

        status = clGetDeviceIDs(platforms[i], CL_DEVICE_TYPE_GPU, device_count, devices, NULL);
        if (status != CL_SUCCESS) {
            printf("faield to get Device IDs in Initialize_OpenCL\n");
            return 1;
        }

        chosen_platform = platforms[i];
        
        break;
    }

    if (device_count == 0){
        printf("No GPU detected, returning to CPU conversion\n");
        return 2;
    }
    else {
        printf("GPU detected, continuing with GPU conversion\n");
    }

    if (chosen_platform != NULL){
        cl_context_properties properties[] = {CL_CONTEXT_PLATFORM, (cl_context_properties)chosen_platform, 0};
        context = clCreateContext(properties, 1, &devices[0], NULL, NULL, &status);
    }
    else {
        printf("chosen_platform is NULL");
        return 1;
    }

    if (status != CL_SUCCESS){
        printf("Failed to create context\n");
        return 3;
    }

    const cl_queue_properties queue_props[] = {0}; 
    command_queue = clCreateCommandQueueWithProperties(context, devices[0], queue_props, &status);

    if (status != CL_SUCCESS){
        printf("Failed to create command queue\n");
        return 4;
    }

    return 0;
}

int load_image_to_buffer(char *source){
    unsigned char *image = NULL;
    int response = load_image(&image, source, &image_width, &image_height);
    if (response != SUCCESS){
        printf("Failed to load image\n");
        return 6;
    }

    image_size = (size_t)image_width * image_height * 3;

    cl_int status;

    original_image = clCreateBuffer(context, CL_MEM_READ_ONLY, image_size, NULL, &status);
    if (status != CL_SUCCESS){
        stbi_image_free(image);
        printf("Failed to create buffer\n");
        return 5;
    }

    status = clEnqueueWriteBuffer(command_queue, original_image, CL_TRUE, 0, image_size, image, 0, NULL, NULL);
    if (status != CL_SUCCESS){
        stbi_image_free(image);
        printf("Failed to write to buffer\n");
        return 5;
    }

    stbi_image_free(image);
    return 0;
}

int check_for_devices(){
    cl_uint platform_count;
    if ((clGetPlatformIDs(0, NULL, &platform_count)) != CL_SUCCESS || platform_count == 0){
        printf("No platform available\n");
        return 1;
    }

    cl_platform_id platforms[platform_count];
    if ((clGetPlatformIDs(platform_count, platforms, NULL)) != CL_SUCCESS){
        printf("Couldn't get platform names\n");
        return 1;
    }

    cl_uint num_device = 0;
    cl_device_id *device = NULL;

    for (int i = 0; i < (int)platform_count; i++){
        cl_int status = clGetDeviceIDs(platforms[i], CL_DEVICE_TYPE_GPU, 0, NULL, &num_device);

        if (status != CL_SUCCESS || num_device == 0) continue;

        device = malloc(sizeof(cl_device_id) * num_device);
        clGetDeviceIDs(platforms[i], CL_DEVICE_TYPE_GPU, num_device, device, NULL);
        
        break;
    }

    if (num_device == 0){
        printf("No GPU detected, returning to CPU conversion\n");
        free(device);
        return 2;
    }
    else {
        printf("GPU detected, continuing with GPU conversion\n");
    }   
    free(device);
    return 0;
}

int initialise_ascii_map(){
    cl_int status;
    size_t buffer_size = (size_t)image_horizontal_sections * (size_t)image_vertical_sections * sizeof(AsciiCell);
    ascii_map = clCreateBuffer(context, CL_MEM_WRITE_ONLY, buffer_size, NULL, &status);

    if (status != CL_SUCCESS){
        printf("Failed to create buffer for ascii_map");
        return 1;
    }
    return 0;
}

int read_kernel_file(){
    FILE *file = fopen("src/kernel.cl", "rb");

    if (!file){
        printf("Failed to open kernel.cl\n");
        return 1;
    }

    fseek(file, 0, SEEK_END);
    long kernel_size = ftell(file);
    rewind(file);

    kernel_code = malloc(kernel_size + 1);
    if (kernel_code == NULL){
        printf("Failed to allocate memory for Kernel Code\n");
        fclose(file);
        return 1;
    }

    if (fread(kernel_code, 1, kernel_size, file) != (size_t)kernel_size){
        printf("Failed to copy kernel code\n");
        free(kernel_code);
        fclose(file);
        return 1;
    }
    kernel_code[kernel_size] = '\0';

    fclose(file);
    return 0;
}

int compile_kernel_file(){
    cl_int status;
    program = clCreateProgramWithSource(context, 1, (const char**)&kernel_code, NULL, &status);
    if (status != CL_SUCCESS){
        printf("Failed to create program\n");
        return 1;
    }

    status = clBuildProgram(program, 1, &devices[0], NULL, NULL, NULL);

    size_t log_size;

    clGetProgramBuildInfo(
        program,
        devices[0],
        CL_PROGRAM_BUILD_LOG,
        0,
        NULL,
        &log_size
    );

    char *log = malloc(log_size + 1);
    if (log == NULL || log_size <= 0){
        printf("Failed to allocate memory for log\n");
        return 1;
    }

    clGetProgramBuildInfo(
        program,
        devices[0],
        CL_PROGRAM_BUILD_LOG,
        log_size,
        log,
        NULL
    );

    log[log_size] = '\0';

    printf("Build log:\n%s\n", log);

    free(log);

    if (status != CL_SUCCESS){
        printf("Failed to compile program\n");
        return 1;
    }

    return 0;
}

int select_kernel(char *kernel_name){
    cl_int status;
    kernel = clCreateKernel(program, kernel_name, &status);
    if (status != CL_SUCCESS){
        printf("Failed to create kernel object");
        return 1;
    }

    return 0;
}

void kernel_grayscale_args(){
    clSetKernelArg(kernel, 0, sizeof(cl_mem), &original_image);
    clSetKernelArg(kernel, 1, sizeof(cl_mem), &ascii_map);
    clSetKernelArg(kernel, 2, sizeof(int), &image_width);
    clSetKernelArg(kernel, 3, sizeof(int), &image_height);
    clSetKernelArg(kernel, 4, sizeof(int), &image_horizontal_sections);
    clSetKernelArg(kernel, 5, sizeof(int), &image_vertical_sections);
    clSetKernelArg(kernel, 6, sizeof(int), &ramp_size);

}

void kernel_ascii_to_image_args() {
    clSetKernelArg(kernel, 0, sizeof(cl_mem), &ascii_map);
    clSetKernelArg(kernel, 1, sizeof(cl_mem), &output_image);
    clSetKernelArg(kernel, 2, sizeof(cl_mem), &bitmap_meta);
    clSetKernelArg(kernel, 3, sizeof(cl_mem), &bitmap);
    clSetKernelArg(kernel, 4, sizeof(int), &image_horizontal_sections);
    clSetKernelArg(kernel, 5, sizeof(int), &image_vertical_sections);
    clSetKernelArg(kernel, 6, sizeof(int), &advance_px);
    clSetKernelArg(kernel, 7, sizeof(int), &lineHeight);
    clSetKernelArg(kernel, 8, sizeof(int), &baseline);
    clSetKernelArg(kernel, 9, sizeof(int), &output_width);
    clSetKernelArg(kernel, 10, sizeof(int), &output_height);
}

int Enqueue_Kernel(){
    cl_int status;
    status = clEnqueueNDRangeKernel(command_queue, kernel, 2, NULL, work_items_size, NULL, 0, NULL, NULL);
    if (status != CL_SUCCESS){
        printf("Failed to Enqueue Kernel\n");
        return 1;
    }
    return 0;
}

int read_sequece(){
    cl_int status;
    size_t sequence_size = (size_t)image_horizontal_sections * (size_t)image_vertical_sections * sizeof(AsciiCell);

    sequence = malloc(sequence_size); 
    if (sequence == NULL) {
        printf("Failed to allocate memory for final_image in Read_Output\n");
        return 1;
    }

    status = clEnqueueReadBuffer(command_queue, ascii_map, CL_TRUE, 0, sequence_size, sequence, 0, NULL, NULL);
    if (status != CL_SUCCESS){
        printf("Failed to read the output Buffer in Read_Output\n");
        return 1;
    }
    return 0;
}

int Read_Output(){
    cl_int status;
    size_t final_image_size = (size_t)output_width * (size_t)output_height * 3;

    final_image = malloc(final_image_size); 
    if (final_image == NULL) {
        printf("Failed to allocate memory for final_image in Read_Output\n");
        return 1;
    }

    status = clEnqueueReadBuffer(command_queue, output_image, CL_TRUE, 0, final_image_size, final_image, 0, NULL, NULL);
    if (status != CL_SUCCESS){
        printf("Failed to read the output Buffer in Read_Output\n");
        return 1;
    }
    return 0;
}

int prepare_glyph_cache(){
    size_t total_bytes = 0;
    for(int i = 0; i < ramp_size; i++){
        total_bytes += (size_t)cache[i].bitmap_width * (size_t)cache[i].bitmap_height;
    }

    unsigned char *bitmap_temp = malloc(total_bytes);
    if (bitmap_temp == NULL){
        printf("Failed to allocate memory for bitmaps\n");
        return 1;
    }

    GpuGlyphCache *glyph_cache = malloc((size_t)ramp_size * sizeof(GpuGlyphCache));
    if (glyph_cache == NULL){
        printf("Failed to allocate memory for glyph_cache\n");
        return 1;
    }

    size_t offset = 0;

    for(int i = 0; i < ramp_size; i++){
        size_t temp = (size_t)cache[i].bitmap_width * (size_t)cache[i].bitmap_height;

        glyph_cache[i].bitmap_offset = (int)offset;
        glyph_cache[i].bitmap_width  = cache[i].bitmap_width;
        glyph_cache[i].bitmap_height = cache[i].bitmap_height;
        glyph_cache[i].x_offset      = cache[i].x_offset;
        glyph_cache[i].y_offset      = cache[i].y_offset;

        if (cache[i].bitmap && temp > 0) {
            memcpy(bitmap_temp + offset, cache[i].bitmap, temp);
            offset += temp; // advances for i + 1
        }
    }

    cl_int status;

    bitmap = clCreateBuffer(context, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, total_bytes, bitmap_temp, &status);
    if (status != CL_SUCCESS){
        free(bitmap_temp);
        free(glyph_cache);
        printf("Failed to allocate buffer for bitmap\n");
        return 1;
    }

    size_t bitmap_meta_size = (size_t)ramp_size * sizeof(GpuGlyphCache);
    bitmap_meta = clCreateBuffer(context, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, bitmap_meta_size, glyph_cache, &status);
    if (status != CL_SUCCESS){
        free(bitmap_temp);
        free(glyph_cache);
        printf("Failed to allocate buffer for bitmap_meta\n");
        return 1;
    }

    free(glyph_cache);
    free(bitmap_temp);
    return 0;
}

int ready_output_buffer() {
    cl_int status;
    size_t output_size = (size_t)output_height * (size_t)output_width * 3;
    output_image = clCreateBuffer(context, CL_MEM_WRITE_ONLY, output_size, NULL, &status);
    if (status != CL_SUCCESS) {
        printf("Failed to allocate buffer for output_image in ready_output_buffer\n");
        return 1;
    }
    return 0;
}

void cleanup_opencl() {
    if (kernel) {
        clReleaseKernel(kernel);
        kernel = NULL;
    }
    if (program) {
        clReleaseProgram(program);
        program = NULL;
    }
    if (ascii_map) {
        clReleaseMemObject(ascii_map);
        ascii_map = NULL;
    }
    if (original_image) {
        clReleaseMemObject(original_image);
        original_image = NULL;
    }
    if (output_image) {
        clReleaseMemObject(output_image);
        output_image = NULL;
    }
    if (bitmap) {
        clReleaseMemObject(bitmap);
        bitmap = NULL;
    }
    if (bitmap_meta) {
        clReleaseMemObject(bitmap_meta);
        bitmap_meta = NULL;
    }
    if (command_queue) {
        clFlush(command_queue);
        clFinish(command_queue);
        clReleaseCommandQueue(command_queue);
        command_queue = NULL;
    }
    if (context) {
        clReleaseContext(context);
        context = NULL;
    }

    free(devices);
    devices = NULL;
    device_count = 0;

    free(kernel_code);
    kernel_code = NULL;

    free(cache);
    free(font_buffer);
    free(final_image);
}

int GPU(char *source){
    int status = 1;

    if (Initialize_OpenCL() != SUCCESS) goto cleanup;
    if (load_image_to_buffer(source) != SUCCESS) goto cleanup;
    if (load_font(&font, &font_buffer) != SUCCESS) goto cleanup;

    get_font_dimensions(font, &baseline, &lineHeight, &advance_px, &scale);

    image_horizontal_sections = (image_width < 300) ? image_width : 300;
    image_vertical_sections = (int)round(image_horizontal_sections * ((double)image_height/image_width) * ((double)advance_px/lineHeight));

    if (initialise_ascii_map() != SUCCESS) goto cleanup;
    if (read_kernel_file() != SUCCESS) goto cleanup;
    if (compile_kernel_file() != SUCCESS) goto cleanup;

    work_items_size[0] = image_horizontal_sections;
    work_items_size[1] = image_vertical_sections;

    if (select_kernel("grayscale") != SUCCESS) goto cleanup;

    kernel_grayscale_args();

    if (Enqueue_Kernel() != SUCCESS) goto cleanup;

    cache_ramp(ramp, &cache, font, scale);
    
    if (prepare_glyph_cache() != SUCCESS) goto cleanup;

    output_height = (int)round(lineHeight * image_vertical_sections);
    output_width = (int)round(advance_px * image_horizontal_sections);

    work_items_size[0] = output_width;
    work_items_size[1] = output_height;

    if (select_kernel("ascii_to_image") != SUCCESS) goto cleanup;
    if (ready_output_buffer() != SUCCESS) goto cleanup;

    kernel_ascii_to_image_args();

    if (Enqueue_Kernel() != SUCCESS) goto cleanup;
    if (Read_Output() != SUCCESS) goto cleanup;

    const char *new_path = get_new_path(source);

    if (read_sequece() != SUCCESS) goto cleanup;

    save_as_png(new_path, output_width, output_height, final_image);
    write_in_txt(ramp, sequence, image_horizontal_sections, image_vertical_sections);

    status = SUCCESS;
    //Release OpenCL objects
    cleanup:
        cleanup_opencl();
        return status;
}