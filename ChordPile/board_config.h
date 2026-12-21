#pragma once
#include <Arduino.h>

// The Arduino board selection sets the architecture and ESP32 chip target.
#if defined(ARDUINO_ARCH_ESP32)
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32C3)
// ESP32-C3 SuperMini. Keep boot straps and native USB pins free.
constexpr int SDA_PIN = 4, SCL_PIN = 5;
constexpr int ENC_A = 6, ENC_B = 7, ENC_SW = 3;
constexpr int BUZZER_PIN = 10;
#else
constexpr int SDA_PIN = 21, SCL_PIN = 22;
constexpr int ENC_A = 32, ENC_B = 33, ENC_SW = 25;
constexpr int BUZZER_PIN = 26;
#endif
constexpr auto BUTTON_PIN_MODE = INPUT_PULLUP;
#define CHORDPILE_ISR_ATTR ARDUINO_ISR_ATTR
#elif defined(ARDUINO_ARCH_ESP8266)
constexpr int SDA_PIN = 4, SCL_PIN = 5; // NodeMCU D2, D1
constexpr int ENC_A = 14, ENC_B = 12, ENC_SW = 16; // D5, D6, D0
constexpr int BUZZER_PIN = 13; // D7
constexpr auto BUTTON_PIN_MODE = INPUT; // D0 needs an external pull-up.
#define CHORDPILE_ISR_ATTR IRAM_ATTR
#else
#error "Select ESP32 Dev Module, ESP32C3 Dev Module, or NodeMCU 1.0 (ESP-12E Module) in the Arduino IDE."
#endif
