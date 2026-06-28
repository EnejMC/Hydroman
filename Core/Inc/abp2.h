#pragma once
#include "main.h"

#define ABP2_DEFAULT_ADDR    0x28
#define ABP2_015PG_PMAX_PSI  15.0f
#define ABP2_015PG_PMIN_PSI   0.0f

typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint8_t            addr;
    float              p_min;
    float              p_max;
} ABP2_t;

typedef enum {
    ABP2_OK          = 0,
    ABP2_ERR_I2C,
    ABP2_ERR_BUSY,      /* sensor still converting — retry after 5+ ms */
    ABP2_ERR_NOT_PWRD,  /* VDD issue (status byte bit 6 = 0) */
    ABP2_ERR_FAULT,     /* memory integrity or math saturation */
} ABP2_Status;

void        ABP2_Init(ABP2_t *dev, I2C_HandleTypeDef *hi2c, uint8_t addr,
                      float p_min, float p_max);
ABP2_Status ABP2_Read(ABP2_t *dev, float *pressure_psi, float *temp_c);
