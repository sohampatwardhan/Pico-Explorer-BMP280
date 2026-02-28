#include <cstdio>
#include <cstring>
#include <string>

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"

#include "pico_explorer.hpp"
#include "drivers/st7789/st7789.hpp"
#include "libraries/pico_graphics/pico_graphics.hpp"

using namespace pimoroni;

// ── Pin definitions ─────────────────────────────────────────────────────────
// BMP280 on I2C0: GP20 (SDA), GP21 (SCL) — the Explorer's I2C header.
// GP20 doubles as the display backlight pin. Using PICO_EXPLORER_ONBOARD for
// the ST7789 avoids the driver claiming GP20 for PWM.  The I2C pull-up keeps
// GP20 high, which keeps the backlight on.

static constexpr uint I2C_SDA_PIN = 20;
static constexpr uint I2C_SCL_PIN = 21;
static constexpr uint8_t BMP280_ADDR = 0x77;  // SDO wired high

// ── BMP280 calibration data ─────────────────────────────────────────────────

static uint16_t dig_T1;
static int16_t  dig_T2;
static int16_t  dig_T3;

typedef int32_t BMP280_S32_t;
static BMP280_S32_t t_fine;

// Bosch BMP280 temperature compensation (from datasheet / professor's reference)
static BMP280_S32_t bmp280_compensate_T_int32(BMP280_S32_t adc_T) {
    BMP280_S32_t var1, var2, T;
    var1 = ((((adc_T >> 3) - ((BMP280_S32_t)dig_T1 << 1))) * ((BMP280_S32_t)dig_T2)) >> 11;
    var2 = (((((adc_T >> 4) - ((BMP280_S32_t)dig_T1)) *
              ((adc_T >> 4) - ((BMP280_S32_t)dig_T1))) >> 12) *
            ((BMP280_S32_t)dig_T3)) >> 14;
    t_fine = var1 + var2;
    T = (t_fine * 5 + 128) >> 8;
    return T;
}

// ── BMP280 I2C helpers ──────────────────────────────────────────────────────

static void bmp280_read_registers(uint8_t reg, uint8_t *buf, uint16_t len) {
    i2c_write_blocking(i2c0, BMP280_ADDR, &reg, 1, true);   // nostop=true
    i2c_read_blocking(i2c0, BMP280_ADDR, buf, len, false);
}

static void bmp280_write_register(uint8_t reg, uint8_t data) {
    uint8_t buf[2] = {reg, data};
    i2c_write_blocking(i2c0, BMP280_ADDR, buf, 2, false);
}

// Configure BMP280 and read calibration data.  Returns true on success.
static bool bmp280_init() {
    // Init I2C0 at 100 kHz
    i2c_init(i2c0, 100 * 1000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    // Scan I2C bus to find connected devices
    printf("I2C bus scan:\n");
    bool found_any = false;
    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        uint8_t dummy;
        int ret = i2c_read_blocking(i2c0, addr, &dummy, 1, false);
        if (ret >= 0) {
            printf("  Found device at 0x%02x\n", addr);
            found_any = true;
        }
    }
    if (!found_any) {
        printf("  No devices found! Check wiring.\n");
        return false;
    }

    // Write ctrl_meas (0xF4): osrs_t=101 (×16), osrs_p=101 (×16), mode=11 (normal)
    bmp280_write_register(0xF4, 0b10110111);

    // Read chip ID (register 0xD0) — should be 0x58
    uint8_t id = 0;
    bmp280_read_registers(0xD0, &id, 1);
    printf("BMP280 chip ID: 0x%02x\n", id);
    if (id != 0x58) {
        printf("ERROR: expected 0x58, got 0x%02x\n", id);
        return false;
    }

    // Read temperature calibration: dig_T1..T3 at registers 0x88..0x8D (6 bytes)
    uint8_t cal[6];
    bmp280_read_registers(0x88, cal, 6);
    dig_T1 = (uint16_t)(cal[0] | (cal[1] << 8));
    dig_T2 = (int16_t)(cal[2] | (cal[3] << 8));
    dig_T3 = (int16_t)(cal[4] | (cal[5] << 8));
    printf("dig_T1=%u  dig_T2=%d  dig_T3=%d\n", dig_T1, dig_T2, dig_T3);

    return true;
}

// Read raw 20-bit temperature and return compensated value in 0.01 °C units.
static float bmp280_read_temperature() {
    uint8_t buf[3];
    bmp280_read_registers(0xFA, buf, 3);  // temp_msb, temp_lsb, temp_xlsb

    int32_t adc_T = ((int32_t)buf[0] << 12) | ((int32_t)buf[1] << 4) |
                    (((int32_t)buf[2] & 0xF0) >> 4);

    return (float)bmp280_compensate_T_int32(adc_T) / 100.0f;
}

// ── Display setup ───────────────────────────────────────────────────────────
// PICO_EXPLORER_ONBOARD sets BL=PIN_UNUSED so the ST7789 driver won't claim
// GP20 for PWM — leaving it free for I2C.  The I2C pull-up on SDA (GP20)
// holds the backlight transistor high.

ST7789 st7789(PicoExplorer::WIDTH, PicoExplorer::HEIGHT, ROTATE_0, false,
              get_spi_pins(PICO_EXPLORER_ONBOARD));
PicoGraphics_PenRGB332 graphics(st7789.width, st7789.height, nullptr);

// ── Main ────────────────────────────────────────────────────────────────────

int main() {
    stdio_init_all();
    sleep_ms(2000);  // allow USB serial to connect

    printf("Pico Explorer BMP280 — starting\n");

    if (!bmp280_init()) {
        printf("BMP280 init failed — halting\n");

        Pen WHITE = graphics.create_pen(255, 255, 255);
        Pen RED   = graphics.create_pen(200, 0, 0);
        graphics.set_pen(RED);
        graphics.clear();
        graphics.set_pen(WHITE);
        graphics.text("BMP280 init failed!", Point(10, 100), 220);
        st7789.update(&graphics);

        while (true) tight_loop_contents();
    }

    Pen BG    = graphics.create_pen(20, 30, 40);
    Pen WHITE = graphics.create_pen(255, 255, 255);
    Pen CYAN  = graphics.create_pen(0, 200, 200);

    while (true) {
        float temp_c = bmp280_read_temperature();
        float temp_f = temp_c * 9.0f / 5.0f + 32.0f;
        printf("Temperature: %.2f C  (%.2f F)\n", temp_c, temp_f);

        graphics.set_pen(BG);
        graphics.clear();

        graphics.set_pen(WHITE);
        graphics.text("BMP280 Sensor", Point(30, 20), 220, 3);

        graphics.set_pen(CYAN);

        char buf[32];
        snprintf(buf, sizeof(buf), "%.1f C", temp_c);
        graphics.text(buf, Point(40, 80), 220, 4);

        snprintf(buf, sizeof(buf), "%.1f F", temp_f);
        graphics.text(buf, Point(40, 130), 220, 4);

        st7789.update(&graphics);

        sleep_ms(1000);
    }

    return 0;
}
