/**
 * @file bq25756e_platform_i2c.c
 * @brief Platform-specific I2C implementations for the BQ25756E library.
 *
 * Arduino/ESP32 path uses Wire (via a thin C++ shim); STM32 path uses
 * HAL_I2C_Mem_Read / HAL_I2C_Mem_Write directly.
 *
 * @copyright Copyright (c) 2026 Theo Heng
 * @license MIT License. See LICENSE file for details.
 */

#include "bq25756e_platform_i2c.h"

/* ──────────────────── Arduino / ESP32 ──────────────────── */
/*
 * Wire is a C++ object, so it cannot be called directly from a .c file.
 * On Arduino/ESP32 platforms compile this translation unit as C++ (rename
 * the file to bq25756e_platform_i2c.cpp) OR provide a separate thin C++
 * shim that exposes the four primitives below as plain C functions:
 *
 *   void    bq25756e_wire_begin_tx(uint8_t addr);
 *   void    bq25756e_wire_write(uint8_t b);
 *   uint8_t bq25756e_wire_end_tx(bool stop);
 *   uint8_t bq25756e_wire_request(uint8_t addr, uint8_t len);
 *   int     bq25756e_wire_available(void);
 *   uint8_t bq25756e_wire_read(void);
 *
 * Declare them in a companion header and include it here.
 * For simplicity the Arduino implementations below call those shims.
 *
 * If you prefer to keep a single .cpp file for Arduino, simply rename
 * this file to bq25756e_platform_i2c.cpp; the rest of the code is valid
 * C++ unchanged.
 */

#ifdef BQ25756E_PLATFORM_ARDUINO
/* Forward declarations of the Wire shim (implemented in bq25756e_wire_shim.cpp) */
extern void    bq25756e_wire_begin_tx(uint8_t addr);
extern void    bq25756e_wire_write_byte(uint8_t b);
extern uint8_t bq25756e_wire_end_tx(bool stop);
extern uint8_t bq25756e_wire_request(uint8_t addr, uint8_t len);
extern int     bq25756e_wire_available(void);
extern uint8_t bq25756e_wire_read_byte(void);
#endif /* BQ25756E_PLATFORM_ARDUINO */

/* ──────────────────── STM32 handle ──────────────────── */

#ifdef BQ25756E_PLATFORM_STM32
static I2C_HandleTypeDef* bq25756e_i2c_handle = NULL;

/* Finite per-transfer timeout (ms). Replaces HAL_MAX_DELAY so a stuck bus or
 * a NACKing/absent BQ25756E can no longer block the main loop forever. */
#define BQ25756E_I2C_TIMEOUT_MS  25

/**
 * @brief Sets the I2C handle for STM32 platforms.
 * @param hi2c Pointer to the I2C_HandleTypeDef structure.
 */
void bq25756e_i2c_set_handle(I2C_HandleTypeDef* hi2c) {
    bq25756e_i2c_handle = hi2c;
}

/**
 * @brief Recover the I2C peripheral after a failed transfer.
 *
 * A timeout or bus error can leave the HAL/peripheral in a BUSY state where
 * every subsequent transfer fails. DeInit + Init runs the MSP teardown/setup
 * (GPIO + clock), which clears the peripheral state and, on STM32G4, releases
 * a bus stuck by a slave holding SDA. Only invoked on the error path.
 */
static void bq25756e_i2c_recover(void) {
    if (bq25756e_i2c_handle == NULL) {
        return;
    }
    HAL_I2C_DeInit(bq25756e_i2c_handle);
    HAL_I2C_Init(bq25756e_i2c_handle);
}
#endif /* BQ25756E_PLATFORM_STM32 */

/* ──────────────────── Write 8-bit register ──────────────────── */

/**
 * @brief Write an 8-bit value to a specific BQ25756E register.
 * @param device_address The I2C address of the BQ25756E.
 * @param reg The register address to write to.
 * @param value The 8-bit value to write.
 */
void bq25756e_i2c_write_register(uint8_t device_address, uint8_t reg, uint8_t value) {
#ifdef BQ25756E_PLATFORM_ARDUINO
    bq25756e_wire_begin_tx(device_address);
    bq25756e_wire_write_byte(reg);
    bq25756e_wire_write_byte(value);
    bq25756e_wire_end_tx(true);
#elif defined(BQ25756E_PLATFORM_STM32)
    if (bq25756e_i2c_handle == NULL) {
        return;
    }
    if (HAL_I2C_Mem_Write(bq25756e_i2c_handle,
                          (uint16_t)(device_address << 1),
                          reg,
                          I2C_MEMADD_SIZE_8BIT,
                          &value, 1,
                          BQ25756E_I2C_TIMEOUT_MS) != HAL_OK) {
        bq25756e_i2c_recover();
    }
#endif
}

/* ──────────────────── Write 16-bit register ──────────────────── */

/**
 * @brief Write a 16-bit value to a specific BQ25756E register.
 * BQ25756E expects LSB first, then MSB for the data payload.
 * @param device_address The I2C address of the BQ25756E.
 * @param reg The register address to write to.
 * @param value The 16-bit value to write.
 */
void bq25756e_i2c_write_register16(uint8_t device_address, uint8_t reg, uint16_t value) {
#ifdef BQ25756E_PLATFORM_ARDUINO
    bq25756e_wire_begin_tx(device_address);
    bq25756e_wire_write_byte(reg);
    bq25756e_wire_write_byte((uint8_t)(value & 0xFF));        /* LSB */
    bq25756e_wire_write_byte((uint8_t)((value >> 8) & 0xFF)); /* MSB */
    bq25756e_wire_end_tx(true);
#elif defined(BQ25756E_PLATFORM_STM32)
    if (bq25756e_i2c_handle == NULL) {
        return;
    }
    uint8_t data_payload[2];
    data_payload[0] = (uint8_t)(value & 0xFF);        /* LSB */
    data_payload[1] = (uint8_t)((value >> 8) & 0xFF); /* MSB */

    if (HAL_I2C_Mem_Write(bq25756e_i2c_handle,
                          (uint16_t)(device_address << 1),
                          reg,
                          I2C_MEMADD_SIZE_8BIT,
                          data_payload, 2,
                          BQ25756E_I2C_TIMEOUT_MS) != HAL_OK) {
        bq25756e_i2c_recover();
    }
#endif
}

/* ──────────────────── Read 8-bit register ──────────────────── */

/**
 * @brief Read an 8-bit value from a specific BQ25756E register.
 * @param device_address The I2C address of the BQ25756E.
 * @param reg The register address to read from.
 * @return The 8-bit value read from the register, or 0 on error.
 */
uint8_t bq25756e_i2c_read_register(uint8_t device_address, uint8_t reg) {
#ifdef BQ25756E_PLATFORM_ARDUINO
    bq25756e_wire_begin_tx(device_address);
    bq25756e_wire_write_byte(reg);
    if (bq25756e_wire_end_tx(false) != 0) { /* repeated start; check for NACK */
        return 0;
    }
    if (bq25756e_wire_request(device_address, 1) != 1) {
        return 0;
    }
    if (bq25756e_wire_available()) {
        return bq25756e_wire_read_byte();
    }
    return 0;
#elif defined(BQ25756E_PLATFORM_STM32)
    if (bq25756e_i2c_handle == NULL) {
        return 0;
    }
    uint8_t data = 0;
    if (HAL_I2C_Mem_Read(bq25756e_i2c_handle,
                         (uint16_t)(device_address << 1),
                         reg,
                         I2C_MEMADD_SIZE_8BIT,
                         &data, 1,
                         BQ25756E_I2C_TIMEOUT_MS) == HAL_OK) {
        return data;
    }
    bq25756e_i2c_recover();
    return 0;
#endif
}

/* ──────────────────── Read 16-bit register ──────────────────── */

/**
 * @brief Read a 16-bit value from a specific BQ25756E register.
 * BQ25756E returns LSB first, then MSB.
 * @param device_address The I2C address of the BQ25756E.
 * @param reg The register address to read from.
 * @return The 16-bit value read from the register, or 0 on error.
 */
uint16_t bq25756e_i2c_read_register16(uint8_t device_address, uint8_t reg) {
#ifdef BQ25756E_PLATFORM_ARDUINO
    bq25756e_wire_begin_tx(device_address);
    bq25756e_wire_write_byte(reg);
    if (bq25756e_wire_end_tx(false) != 0) {
        return 0;
    }
    if (bq25756e_wire_request(device_address, 2) != 2) {
        return 0;
    }
    if (bq25756e_wire_available() >= 2) {
        uint8_t lsb = bq25756e_wire_read_byte();
        uint8_t msb = bq25756e_wire_read_byte();
        return ((uint16_t)msb << 8) | lsb;
    }
    return 0;
#elif defined(BQ25756E_PLATFORM_STM32)
    if (bq25756e_i2c_handle == NULL) {
        return 0;
    }
    uint8_t data_buffer[2];
    if (HAL_I2C_Mem_Read(bq25756e_i2c_handle,
                         (uint16_t)(device_address << 1),
                         reg,
                         I2C_MEMADD_SIZE_8BIT,
                         data_buffer, 2,
                         BQ25756E_I2C_TIMEOUT_MS) == HAL_OK) {
        /* BQ25756E sends LSB first */
        return ((uint16_t)data_buffer[1] << 8) | data_buffer[0];
    }
    bq25756e_i2c_recover();
    return 0;
#endif
}

/* ──────────────────── Modify register (set/clear bits) ──────────────────── */

/**
 * @brief Modify specific bits in a BQ25756E register.
 * @param device_address The I2C address of the BQ25756E.
 * @param reg The register address.
 * @param mask The bitmask to apply.
 * @param enable true to set bits, false to clear bits.
 */
void bq25756e_i2c_modify_register(uint8_t device_address, uint8_t reg, uint8_t mask, bool enable) {
    uint8_t current_value = bq25756e_i2c_read_register(device_address, reg);
    uint8_t new_value;

    if (enable) {
        new_value = current_value | mask;
    } else {
        new_value = current_value & (uint8_t)(~mask);
    }

    if (new_value != current_value) {
        bq25756e_i2c_write_register(device_address, reg, new_value);
    }
}

/* ──────────────────── Modify register (write bit-field) ──────────────────── */

/**
 * @brief Modify specific bits in a BQ25756E register using a new value for those bits.
 * @param device_address The I2C address of the BQ25756E.
 * @param reg The register address.
 * @param mask The bitmask indicating which bits to modify.
 * @param new_value_for_bits The new value for the bits defined by the mask.
 */
void bq25756e_i2c_modify_register_bits(uint8_t device_address, uint8_t reg, uint8_t mask, uint8_t new_value_for_bits) {
    uint8_t current_value = bq25756e_i2c_read_register(device_address, reg);
    uint8_t new_value = (current_value & (uint8_t)(~mask)) | (new_value_for_bits & mask);

    if (new_value != current_value) {
        bq25756e_i2c_write_register(device_address, reg, new_value);
    }
}
