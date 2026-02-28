# Changelog

## [0.1.0] - 2026-02-28

### Added
- Initial project scaffold with CMake build system targeting Pico W
- BMP280 temperature sensor reading over I2C (GP20/GP21, address 0x77)
- ST7789 240x240 LCD display output via Pimoroni PicoGraphics
- Bosch int32 temperature compensation algorithm
- I2C bus scan on startup for debugging
- USB serial output (temperature + calibration data)
- Standard Pico SDK and Pimoroni library import cmake files
