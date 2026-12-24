// SPDX-License-Identifier: Apache-2.0
// Arduino-ESP32 as an ESP-IDF component. NimBLE, TLS and the board pins stay in C.
#include <Arduino.h>
#include "kit_runtime.h"
#include "nvs_flash.h"

#if ESP_ARDUINO_VERSION != ESP_ARDUINO_VERSION_VAL(3,3,7)
#error "Use Arduino-ESP32 3.3.7 for this reference build."
#endif

extern "C" bool btInUse(void) { return true; }

void setup() {
    lx_starter_setup();
}

void loop() {
    lx_starter_loop();  // Already waits for console input. Do not block for long here.
}

extern "C" void app_main(void) {
    // Stop before initArduino's recovery path if NVS would require an erase.
    ESP_ERROR_CHECK(nvs_flash_init());
    initArduino();
    setup();
    for (;;) loop();
}
