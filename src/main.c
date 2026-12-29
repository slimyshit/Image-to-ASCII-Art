#include <stdio.h>
#include <stdlib.h>
#include "CPU.h"
#include "GPU.h"

#define SUCCESS 0

int main(int argc, char *argv[]){
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <image_path>\n", argv[0]);
        return 1;
    }

    char *path = argv[1];
    int gpu = 0;

    if (argc > 2) {
        if (atoi(argv[2]) == 1 || atoi(argv[2]) == 0) gpu = atoi(argv[2]);
    }

    if (gpu){
        if (GPU(path) != SUCCESS) {
            printf("S~witching to CPU\n");
            return 1;
        }
    }
    else {
        if (CPU(path) != SUCCESS) {
            printf("(CPU) conversion failed\n");
            return 1;
        }
    }

    return 0;
}