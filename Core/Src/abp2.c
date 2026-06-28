#include "abp2.h"

/* Transfer Function A output counts — 10% and 90% of 2^24 (datasheet Table 6) */
#define OUTPUT_MIN  1677722UL
#define OUTPUT_MAX  15099494UL

/* Measurement trigger command (datasheet Section 6.6, Table 22 Step 1) */
static const uint8_t CMD[3] = { 0xAA, 0x00, 0x00 };

/* Status byte bit masks (datasheet Table 20) */
#define STATUS_POWER_ON  (1u << 6)
#define STATUS_BUSY      (1u << 5)
#define STATUS_MEM_ERR   (1u << 2)
#define STATUS_MATH_SAT  (1u << 0)

void ABP2_Init(ABP2_t *dev, I2C_HandleTypeDef *hi2c, uint8_t addr,
               float p_min, float p_max)
{
    dev->hi2c  = hi2c;
    dev->addr  = addr;
    dev->p_min = p_min;
    dev->p_max = p_max;
}

ABP2_Status ABP2_Read(ABP2_t *dev, float *pressure_psi, float *temp_c)
{
    uint16_t hal_addr = (uint16_t)(dev->addr << 1);

    /* Step 1: write trigger — START + 0x50(W) + ACK + 0xAA + ACK + 0x00 + ACK + 0x00 + ACK + STOP */
    if (HAL_I2C_Master_Transmit(dev->hi2c, hal_addr,
                                (uint8_t *)CMD, 3, 50) != HAL_OK)
        return ABP2_ERR_I2C;

    /* Step 2: wait for conversion — reference code (datasheet §6.8) uses 10 ms */
    HAL_Delay(10);

    /* Step 3: read 7 bytes — START + 0x51(R) + ACK + status + ACK + p[23:16] + ACK
     *                        + p[15:8] + ACK + p[7:0] + ACK + t[23:16] + ACK
     *                        + t[15:8] + ACK + t[7:0] + NACK + STOP             */
    uint8_t buf[7] = {0};
    if (HAL_I2C_Master_Receive(dev->hi2c, hal_addr, buf, 7, 50) != HAL_OK)
        return ABP2_ERR_I2C;

    if (!(buf[0] & STATUS_POWER_ON)) return ABP2_ERR_NOT_PWRD;
    if   (buf[0] & STATUS_BUSY)      return ABP2_ERR_BUSY;
    if   (buf[0] & STATUS_MEM_ERR)   return ABP2_ERR_FAULT;
    if   (buf[0] & STATUS_MATH_SAT)  return ABP2_ERR_FAULT;

    /* data[3] + data[2]*256 + data[1]*65536  (matches datasheet §6.8 reference code) */
    uint32_t raw_p = ((uint32_t)buf[1] << 16) | ((uint32_t)buf[2] << 8) | buf[3];
    uint32_t raw_t = ((uint32_t)buf[4] << 16) | ((uint32_t)buf[5] << 8) | buf[6];

    if (pressure_psi)
        *pressure_psi = (float)(raw_p - OUTPUT_MIN)
                        * (dev->p_max - dev->p_min)
                        / (float)(OUTPUT_MAX - OUTPUT_MIN)
                        + dev->p_min;

    if (temp_c)
        *temp_c = (float)raw_t * 200.0f / 16777215.0f - 50.0f;

    return ABP2_OK;
}
