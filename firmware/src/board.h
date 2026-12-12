// Per-board settings. A PlatformIO environment picks its board with a -DBOARD_xxx flag;
// with no flag the build is for the SparkFun ESP32 Thing, exactly as before.
#pragma once

#if defined(BOARD_XIAO_C3)
// Seeed Studio XIAO ESP32-C3
#define BOARD_NAME "XIAO ESP32-C3"
#define RESET_BTN_PIN 9   // BOOT button (GPIO9, active low)
#define LED_PIN -1        // no user LED (only the charge LED, which software cannot drive)
#define I2C_SDA 6         // D4
#define I2C_SCL 7         // D5
#else
// SparkFun ESP32 Thing
#define BOARD_NAME "SparkFun ESP32 Thing"
#define RESET_BTN_PIN 0   // BOOT / "0" button (GPIO0, active low)
#define LED_PIN 5         // blue LED
// I2C: the Arduino default pins (SDA 21, SCL 22)
#endif
