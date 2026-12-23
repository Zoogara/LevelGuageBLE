// Per-board settings. A PlatformIO environment picks its board with a -DBOARD_xxx flag;
// with no flag the build is for the SparkFun ESP32 Thing, exactly as before.
#pragma once

#if defined(BOARD_XIAO_C3)
// Seeed Studio XIAO ESP32-C3
#define BOARD_NAME "XIAO ESP32-C3"
#define RESET_BTN_PIN 9   // BOOT button (GPIO9, active low)
#define LED_PIN 4         // D2 / GPIO4: external power LED, 680 ohm to the LED anode, cathode to GND
#define LED_HEARTBEAT 1  // short blink every 5 s so it costs almost no battery
#define I2C_SDA 6         // D4
#define I2C_SCL 7         // D5
#define BATT_ADC_PIN 3   // D1 / GPIO3 (ADC1): battery sense, see hardware/xiao-c3-schematic.svg
#ifndef BATT_DIVIDER  // the xiao_c3_v1 environment sets 2.0 for the first build
#define BATT_DIVIDER 5.56f // 25 V sensor module, 820 k + 180 k: battery voltage = 5.56 x the pin voltage (calibrate)
#endif
#else
// SparkFun ESP32 Thing
#define BOARD_NAME "SparkFun ESP32 Thing"
#define RESET_BTN_PIN 0   // BOOT / "0" button (GPIO0, active low)
#define LED_PIN 5         // blue LED
// I2C: the Arduino default pins (SDA 21, SCL 22)
#endif
