# Image to ASCII

<p align="center">
  <strong>Transform images into ASCII art using C.</strong>
  <br>
  A lightweight image-to-ASCII converter with CPU and GPU rendering through OpenCL.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Language-C-A8B9CC?style=flat-square&logo=c&logoColor=white" alt="C">
  <img src="https://img.shields.io/badge/Compute-OpenCL-ED6C00?style=flat-square" alt="OpenCL">
  <img src="https://img.shields.io/badge/Platform-Linux%20%7C%20Windows-blue?style=flat-square" alt="Linux and Windows">
</p>

---

## Overview

**Image to ASCII** is a command-line application that converts ordinary images into ASCII representations.

The program analyzes image regions, calculates their visual intensity, and maps those values to characters to recreate the original image using text.

Written in C, the project features two rendering implementations:

- **CPU Rendering** — Processes image data using conventional CPU computation.
- **GPU Rendering** — Uses OpenCL to parallelize image processing across compatible devices.

## Preview

<p align="center">
  <i>Original image compared with its ASCII representation.</i>
</p>

<p align="center">
  <img src="assets/original.jpg" width="100%" alt="Original input image">
  &nbsp;&nbsp;
  <img src="assets/ascii_output.png" width="100%" alt="Generated ASCII image (300 characters)">
</p>

## Features

- **CPU Rendering** — Image processing through a CPU implementation.
- **GPU Acceleration** — Parallel computation using OpenCL.
- **Cross-platform Support** — Designed for Linux and Windows.
- **Image Analysis** — Calculate grayscale intensity across image regions.
- **Character Mapping** — Convert visual intensity into ASCII characters.
- **Low-level Implementation** — Written in C with direct control over memory and computation.

## How It Works

The conversion pipeline consists of five main stages:

1. **Image Loading** — Load the input image into memory.
2. **Image Partitioning** — Divide the image into smaller regions.
3. **Grayscale Analysis** — Calculate the visual intensity of each region.
4. **Character Mapping** — Map intensity values to corresponding ASCII characters.
5. **Rendering** — Assemble the characters into the final output.

The GPU implementation uses an OpenCL kernel to distribute processing across multiple work-items, allowing image regions to be processed in parallel.

## Requirements

- GCC or another compatible C compiler.
- OpenCL headers and runtime for GPU rendering.
- A compatible OpenCL device for GPU acceleration.

## Installation

Clone the repository:

```bash
git clone https://github.com/slimyshit/Image-to-ASCII-Art.git
```

### Linux

**Fedora:**

```bash
sudo dnf install gcc make opencl-headers ocl-icd-devel
```

**Ubuntu / Debian:**

```bash
sudo apt install build-essential make opencl-headers ocl-icd-opencl-dev
```

You will also need a compatible OpenCL implementation installed for your GPU.

### Windows

The recommended development environment is MSYS2 with UCRT64.

Install:

- GCC
- OpenCL headers
- An OpenCL runtime compatible with your hardware

## Usage

The program accepts two command-line arguments:

| Argument | Description |
|:---|:---|
| `1` | Path to the input image |
| `2` | GPU rendering flag (`1` = GPU, `0` = CPU) |

### Syntax

```bash
./image-to-ascii <image_path> <gpu_flag>
```

### Examples

**CPU Rendering:**

```bash
./image-to-ascii ./images/example.jpg 0
```

**GPU Rendering (OpenCL):**

```bash
./image-to-ascii ./images/example.jpg 1
```

On Windows, use `image-to-ascii.exe` instead of `./image-to-ascii`.

The second argument determines which rendering implementation is used. GPU rendering requires a compatible OpenCL device and runtime.

The output is stored in the same directory with name  `imagetoascii(count).png`

## Project Structure

```text
.
├── src/
│   ├── main.c
│   ├── CPU.c
│   ├── GPU.c
│   └── kernel.cl
│
├── include/
│   └── common.h
│
├── assets/
│   ├── original.png
│   └── ascii_output.png
│
├── Makefile
└── README.md
```

## Technologies

| Technology | Purpose |
|:---|:---|
| C | Core implementation |
| OpenCL | GPU computation |
| stb_image | Image loading |
| stb_image_write | Image output |
| stb_truetype | Font handling |


## License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file for details.
