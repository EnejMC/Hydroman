/**
 * @file bq25756e_stream_shim.cpp
 * @brief Thin C++ wrapper that exposes Arduino Stream::print() as a plain C function.
 *
 * bq25756e.c calls bq25756e_stream_print() (declared extern) when it needs to
 * write debug text.  This file provides the C++ body so that the main driver
 * can remain pure C.
 *
 * Compile only on Arduino / ESP32 platforms.
 *
 * @copyright Copyright (c) 2026 Theo Heng
 * @license MIT License. See LICENSE file for details.
 */

#include "bq25756e_platform_config.h"

#ifdef BQ25756E_PLATFORM_ARDUINO

#include <Arduino.h>  /* Pull in the Stream class */

extern "C" {

/**
 * @brief Write a C-string to an Arduino Stream (e.g. Serial).
 * @param stream  Opaque pointer that was stored as a void* in BQ25756E_Handle.
 *                Cast internally to Stream*.
 * @param msg     Null-terminated string to print.
 */
void bq25756e_stream_print(void* stream, const char* msg) {
    if (stream) {
        reinterpret_cast<Stream*>(stream)->print(msg);
    }
}

} /* extern "C" */

#endif /* BQ25756E_PLATFORM_ARDUINO */
