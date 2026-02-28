# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

C/C++ firmware for a Raspberry Pi Pico W on a Pimoroni Pico Explorer Base, reading a BMP280 temperature/pressure sensor over SPI. Uses CMake and the Pico SDK with Pimoroni libraries.

## Build System

CMake-based, following the Pimoroni pico-boilerplate pattern. Requires:
- **Pico SDK** — cloned separately, path set via `PICO_SDK_PATH`
- **Pimoroni Pico libraries** — https://github.com/pimoroni/pimoroni-pico (cloned as sibling to SDK or set `PIMORONI_PICO_PATH`)
- **ARM GCC toolchain** — `gcc-arm-none-eabi`
- **CMake** >= 3.12

### Build Commands

```bash
mkdir build && cd build
cmake ..
make -j$(sysctl -n hw.ncpu)
```

Output: `.uf2` file in `build/` — flash by holding BOOTSEL and dragging onto the Pico's USB mass storage.

### CMake Integration

The project uses two import files from the ecosystem:
- `pico_sdk_import.cmake` — standard Pico SDK locator
- `pimoroni_pico_import.cmake` — discovers Pimoroni libraries (looks for `PIMORONI_PICO_PATH`, then sibling dir to SDK, then can fetch via git)

## Hardware & Pin Mapping

### Pico Explorer Base Pin Allocation

| Function              | GPIO Pins                                  |
|-----------------------|--------------------------------------------|
| Display (SPI0)        | MISO=GP16, CS=GP17, SCK=GP18, MOSI=GP19   |
| I2C (Breakout Garden) | SDA=GP20, SCL=GP21, INT=GP22              |
| Buttons               | A=GP12, B=GP13, X=GP14, Y=GP15            |
| Motor 1               | (-) GP8, (+) GP9                           |
| Motor 2               | (-) GP10, (+) GP11                         |
| ADC                   | ADC0=GP26, ADC1=GP27, ADC2=GP28            |
| General Purpose       | GP0–GP7 (100-ohm series resistors)         |

### BMP280 SPI Connection

The onboard display occupies SPI0 (GP16-GP19). The BMP280 must use **SPI1** or share SPI0 with a separate CS. Using SPI1 on the GP0-GP7 header is the cleanest approach.

## Key Pimoroni Library Architecture

The `pimoroni-pico` repo is structured as:
- `drivers/` — low-level C/C++ sensor/chip drivers (bmp280, st7789, etc.)
- `libraries/` — board-level C++ libraries (pico_explorer, pico_graphics, etc.)
- `common/` — shared abstractions (`pimoroni_i2c`, `pimoroni_bus`, `pimoroni_common.hpp` with pin constants)

### BMP280 Driver Limitation

**Pimoroni's BMP280 C++ wrapper (`drivers/bmp280/`) is I2C-only** — it hardcodes `BMP280_I2C_INTF`. However, the underlying Bosch vendor driver (git submodule at `drivers/bmp280/src/`) supports both I2C and SPI via `BMP280_SPI_INTF`. This project needs a custom SPI wrapper around the Bosch driver, implementing `bmp280_com_fptr_t` read/write callbacks using `hardware/spi.h`.

### Pico Explorer Library

`PicoExplorer` class (`libraries/pico_explorer/pico_explorer.hpp`) is a constants/pin-definition class. The display, graphics, buttons, motors, and ADC are composed from separate libraries (`ST7789`, `PicoGraphics_PenRGB332`, `Button`, `Motor`, `Analog`).

## Reference Examples in pimoroni-pico

- `examples/breakout_bmp280/bmp280_basic.cpp` — BMP280 I2C reading (adapt for SPI)
- `examples/pico_explorer/pico_explorer_demo.cpp` — full Explorer demo (display, buttons, ADC, motors)

## Development Notes

- Use Perplexity MCP tools for online research and documentation lookup
- C++ standard: C++17, C standard: C11
- The Pico W variant requires `PICO_BOARD=pico_w` in CMake configuration
