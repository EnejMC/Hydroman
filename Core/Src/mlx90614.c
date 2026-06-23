#include "mlx90614.h"

#define REG_TA    0x06
#define REG_TOBJ1 0x07

void MLX90614_Init(MLX90614_t *dev, I2C_HandleTypeDef *hi2c, uint8_t addr)
{
    dev->hi2c = hi2c;
    dev->addr = addr;
}

static MLX90614_Status read_reg(MLX90614_t *dev, uint8_t reg, float *temp_c)
{
    uint8_t buf[3];
    if (HAL_I2C_Mem_Read(dev->hi2c, (uint16_t)(dev->addr << 1), reg,
                          I2C_MEMADD_SIZE_8BIT, buf, 3, 100) != HAL_OK)
        return MLX90614_ERR_I2C;

    uint16_t raw = ((uint16_t)buf[1] << 8) | buf[0];
    if (raw & 0x8000)
        return MLX90614_ERR_FLAG;

    *temp_c = raw * 0.02f - 273.15f;
    return MLX90614_OK;
}

MLX90614_Status MLX90614_ReadTobj1(MLX90614_t *dev, float *temp_c)
{
    return read_reg(dev, REG_TOBJ1, temp_c);
}

MLX90614_Status MLX90614_ReadTa(MLX90614_t *dev, float *temp_c)
{
    return read_reg(dev, REG_TA, temp_c);
}
