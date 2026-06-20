/**
 * @file bq25756e_wire_shim.h
 * @brief Declaration of the thin C-callable Wire shim for Arduino/ESP32.
 *
 * The Arduino Wire library is C++.  This shim exposes the six primitives
 * needed by bq25756e_platform_i2c.c as plain C functions.  Implement the
 * body in bq25756e_wire_shim.cpp (compiled as C++ by the Arduino toolchain).
 *
 * On STM32 this file is not used.
 *
 * @copyright Copyright (c) 2026 Theo Heng
 * @license MIT License. See LICENSE file for details.
 */

#ifndef BQ25756E_WIRE_SHIM_H
#define BQ25756E_WIRE_SHIM_H

#include "bq25756e_platform_config.h"

#ifdef BQ25756E_PLATFORM_ARDUINO

#ifdef __cplusplus
extern "C" {
#endif

void    bq25756e_wire_begin_tx(uint8_t addr);
void    bq25756e_wire_write_byte(uint8_t b);
uint8_t bq25756e_wire_end_tx(bool stop);
uint8_t bq25756e_wire_request(uint8_t addr, uint8_t len);
int     bq25756e_wire_available(void);
uint8_t bq25756e_wire_read_byte(void);

#ifdef __cplusplus
}
#endif

#endif /* BQ25756E_PLATFORM_ARDUINO */
#endif /* BQ25756E_WIRE_SHIM_H */
