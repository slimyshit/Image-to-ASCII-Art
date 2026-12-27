#!/usr/bin/env bash
set -euo pipefail
gcc -Wall -Wextra -O2 -Iinclude -Iexternal \
  src/main.c src/CPU.c src/GPU.c src/common.c \
  -o test -lOpenCL -lm
