#!/usr/bin/env bash
# build.sh - Compile and package the ESP32-C3 bare-metal beverage dispenser firmware

set -euo pipefail

PROJECT_NAME="dispenser_app"
BUILD_DIR="build"
TOOLCHAIN_PREFIX="riscv32-esp-elf"
CC="${TOOLCHAIN_PREFIX}-gcc"
SIZE="${TOOLCHAIN_PREFIX}-size"

if ! command -v "$CC" >/dev/null 2>&1; then
    echo "Error: RISC-V toolchain not found ($CC)."
    echo "Install ESP-IDF and run: . \$HOME/esp/esp-idf/export.sh"
    exit 1
fi

mkdir -p "$BUILD_DIR"

CFLAGS=(
    -march=rv32imc
    -mabi=ilp32
    -Wall
    -Wextra
    -Os
    -ffunction-sections
    -fdata-sections
    -nostdlib
    -nostartfiles
    -ffreestanding
    -T linker.ld
    -Wl,--gc-sections
    -Wl,-Map="$BUILD_DIR/${PROJECT_NAME}.map"
)

echo "=== Building ${PROJECT_NAME} (ESP32-C3 Bare-Metal) ==="
"$CC" "${CFLAGS[@]}" crt0.S src/main.c -o "$BUILD_DIR/${PROJECT_NAME}.elf"
"$SIZE" "$BUILD_DIR/${PROJECT_NAME}.elf"

if command -v esptool.py >/dev/null 2>&1; then
    esptool.py --chip esp32c3 elf2image \
        --flash_mode dio \
        --flash_freq 80m \
        --flash_size 4MB \
        --output "$BUILD_DIR/${PROJECT_NAME}.bin" \
        "$BUILD_DIR/${PROJECT_NAME}.elf"
    echo "Build complete: $BUILD_DIR/${PROJECT_NAME}.bin"
else
    echo "Warning: esptool.py not found in PATH. ELF generated at $BUILD_DIR/${PROJECT_NAME}.elf"
fi
