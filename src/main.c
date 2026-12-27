#include <stdio.h>
#include "CPU.h"
#include "GPU.h"

#define SUCCESS 0

int main(int argc, char *argv[]){
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <image_path>\n", argv[0]);
        return 1;
    }

    char *path = argv[1];
    int status = check_for_devices();
    
    if (status != SUCCESS){
        status = CPU(path);
        if (status != SUCCESS){
            printf("Failed");
            return 1;
        }
        printf("Success");
        return 0;
    }
    else{
        GPU(path);
    }
}