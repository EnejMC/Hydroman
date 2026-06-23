#pragma once
#include "main.h"

#define MLX90614_DEFAULT_ADDR  0x5A

typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint8_t            addr;  /* 7-bit */
} MLX90614_t;

typedef enum {
    MLX90614_OK        = 0,
    MLX90614_ERR_I2C,
    MLX90614_ERR_FLAG,
} MLX90614_Status;

void            MLX90614_Init(MLX90614_t *dev, I2C_HandleTypeDef *hi2c, uint8_t addr);
MLX90614_Status MLX90614_ReadTobj1(MLX90614_t *dev, float *temp_c);
MLX90614_Status MLX90614_ReadTa(MLX90614_t *dev, float *temp_c);
