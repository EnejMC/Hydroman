/**
 * @file bq25756e_wire_shim.cpp
 * @brief Thin C++ wrapper that exposes Arduino Wire as plain C functions.
 *
 * Compiled as C++ by the Arduino / ESP32 toolchain; called from the pure-C
 * bq25756e_platform_i2c.c translation unit via the extern "C" declarations
 * in bq25756e_wire_shim.h.
 *
 * @copyright Copyright (c) 2026 Theo Heng
 * @license MIT License. See LICENSE file for details.
 */

#include "bq25756e_platform_config.h"

#ifdef BQ25756E_PLATFORM_ARDUINO

#include <Wire.h>
#include "bq25756e_wire_shim.h"

extern "C" {

void bq25756e_wire_begin_tx(uint8_t addr) {
    Wire.beginTransmission(addr);
}

void bq25756e_wire_write_byte(uint8_t b) {
    Wire.write(b);
}

uint8_t bq25756e_wire_end_tx(bool stop) {
    return Wire.endTransmission(stop);
}

uint8_t bq25756e_wire_request(uint8_t addr, uint8_t len) {
    return Wire.requestFrom(addr, len);
}

int bq25756e_wire_available(void) {
    return Wire.available();
}

uint8_t bq25756e_wire_read_byte(void) {
    return (uint8_t)Wire.read();
}

} /* extern "C" */

#endif /* BQ25756E_PLATFORM_ARDUINO */
