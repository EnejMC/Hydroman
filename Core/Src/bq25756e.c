/**
 * bq25756e.c - I2C register driver for the TI BQ25756E charge controller
 */
#include "bq25756e.h"
#include <stddef.h>

#define BQ25756E_HAL_ADDR   ((uint16_t)(BQ25756E_I2C_ADDR << 1))

static I2C_HandleTypeDef *s_hi2c = NULL;
static HAL_StatusTypeDef  s_last_status = HAL_ERROR;

/* ---------------- Low-level transfers ----------------------------------- */

static HAL_StatusTypeDef read_bytes(uint8_t reg, uint8_t *buf, uint16_t len)
{
    if (s_hi2c == NULL) {
        s_last_status = HAL_ERROR;
    } else {
        s_last_status = HAL_I2C_Mem_Read(s_hi2c, BQ25756E_HAL_ADDR, reg,
                                         I2C_MEMADD_SIZE_8BIT, buf, len,
                                         BQ25756E_I2C_TIMEOUT_MS);
    }
    return s_last_status;
}

static HAL_StatusTypeDef write_bytes(uint8_t reg, uint8_t *buf, uint16_t len)
{
    if (s_hi2c == NULL) {
        s_last_status = HAL_ERROR;
    } else {
        s_last_status = HAL_I2C_Mem_Write(s_hi2c, BQ25756E_HAL_ADDR, reg,
                                          I2C_MEMADD_SIZE_8BIT, buf, len,
                                          BQ25756E_I2C_TIMEOUT_MS);
    }
    return s_last_status;
}

/* ---------------- Setup and link ---------------------------------------- */

HAL_StatusTypeDef bq25756e_init(I2C_HandleTypeDef *hi2c)
{
    s_hi2c = hi2c;

    if (s_hi2c == NULL) {
        s_last_status = HAL_ERROR;
    } else {
        s_last_status = HAL_I2C_IsDeviceReady(s_hi2c, BQ25756E_HAL_ADDR,
                                              BQ25756E_I2C_TRIALS,
                                              BQ25756E_I2C_TIMEOUT_MS);
    }
    return s_last_status;
}

HAL_StatusTypeDef bq25756e_reinit_i2c(void)
{
    HAL_StatusTypeDef status;
    uint32_t cr1, analog_filter, digital_filter;

    if (s_hi2c == NULL) {
        s_last_status = HAL_ERROR;
        return s_last_status;
    }

    /* HAL_I2C_Init() overwrites CR1, so keep the noise filter settings. */
    cr1            = s_hi2c->Instance->CR1;
    analog_filter  = cr1 & I2C_CR1_ANFOFF;
    digital_filter = (cr1 & I2C_CR1_DNF) >> I2C_CR1_DNF_Pos;

    /* DeInit/Init also run the CubeMX MSP functions (clock, pins, IRQ).
     * Note: this affects every device on this bus. */
    status = HAL_I2C_DeInit(s_hi2c);
    if (status == HAL_OK) {
        status = HAL_I2C_Init(s_hi2c);
    }
    if (status == HAL_OK) {
        status = HAL_I2CEx_ConfigAnalogFilter(s_hi2c, analog_filter);
    }
    if (status == HAL_OK) {
        status = HAL_I2CEx_ConfigDigitalFilter(s_hi2c, digital_filter);
    }

    s_last_status = status;
    return status;
}

bool bq25756e_is_connected(void)
{
    if (s_hi2c == NULL) {
        return false;
    }
    return HAL_I2C_IsDeviceReady(s_hi2c, BQ25756E_HAL_ADDR,
                                 BQ25756E_I2C_TRIALS,
                                 BQ25756E_I2C_TIMEOUT_MS) == HAL_OK;
}

HAL_StatusTypeDef bq25756e_get_last_status(void)
{
    return s_last_status;
}

/* ---------------- 8-bit access ------------------------------------------ */

uint8_t bq25756e_read_reg(uint8_t reg)
{
    uint8_t data = 0U;

    if (read_bytes(reg, &data, 1U) != HAL_OK) {
        return 0xFFU;
    }
    return data;
}

void bq25756e_write_reg(uint8_t reg, uint8_t data)
{
    (void)write_bytes(reg, &data, 1U);
}

void bq25756e_modify_reg(uint8_t reg, uint8_t mask, bool set)
{
    uint8_t data;

    /* If the read fails, write nothing. */
    if (read_bytes(reg, &data, 1U) != HAL_OK) {
        return;
    }
    data = set ? (uint8_t)(data | mask) : (uint8_t)(data & ~mask);
    (void)write_bytes(reg, &data, 1U);
}

void bq25756e_write_field(uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t data;
    uint32_t lsb = (uint32_t)mask & (~(uint32_t)mask + 1U);

    if (read_bytes(reg, &data, 1U) != HAL_OK) {
        return;
    }
    data = (uint8_t)((data & ~mask) | ((value * lsb) & mask));
    (void)write_bytes(reg, &data, 1U);
}

/* ---------------- 16-bit access ----------------------------------------- */

uint16_t bq25756e_read_16bit_reg(uint8_t reg)
{
    uint8_t buf[2] = {0U, 0U};

    if (read_bytes(reg, buf, 2U) != HAL_OK) {
        return 0xFFFFU;
    }
    /* buf[0] = reg (LSB), buf[1] = reg + 1 (MSB) */
    return (uint16_t)(buf[0] | ((uint16_t)buf[1] << 8));
}

void bq25756e_write_16bit_reg(uint8_t reg, uint16_t data)
{
    uint8_t buf[2];

    buf[0] = (uint8_t)(data & 0xFFU);
    buf[1] = (uint8_t)(data >> 8);
    (void)write_bytes(reg, buf, 2U);
}

void bq25756e_modify_16bit_reg(uint8_t reg, uint16_t mask, bool set)
{
    uint16_t data = bq25756e_read_16bit_reg(reg);

    if (s_last_status != HAL_OK) {
        return;
    }
    data = set ? (uint16_t)(data | mask) : (uint16_t)(data & ~mask);
    bq25756e_write_16bit_reg(reg, data);
}

void bq25756e_write_16bit_field(uint8_t reg, uint16_t mask, uint16_t value)
{
    uint32_t lsb = (uint32_t)mask & (~(uint32_t)mask + 1U);
    uint16_t data = bq25756e_read_16bit_reg(reg);

    if (s_last_status != HAL_OK) {
        return;
    }
    data = (uint16_t)((data & ~mask) | ((value * lsb) & mask));
    bq25756e_write_16bit_reg(reg, data);
}

void bq25756e_read(bq25756e_r *out){
	bq25756e_r prebrano = {
		//ADC-ji
		.IAC_ADC          = (int16_t)bq25756e_read_16bit_reg(BQ25756E_REG_IAC_ADC),
		.IBAT_ADC         = (int16_t)bq25756e_read_16bit_reg(BQ25756E_REG_IBAT_ADC),
		.VAC_ADC          = bq25756e_read_16bit_reg(BQ25756E_REG_VAC_ADC),
		.VBAT_ADC         = bq25756e_read_16bit_reg(BQ25756E_REG_VBAT_ADC),
		.VFB_ADC          = bq25756e_read_16bit_reg(BQ25756E_REG_VFB_ADC),

		//Debugiranje
		.VFB_REG          = bq25756e_read_16bit_reg(BQ25756E_REG_VFB_LIMIT),
		.ICHG_REG         = bq25756e_read_16bit_reg(BQ25756E_REG_ICHG_LIMIT),
		.IAC_DPM          = bq25756e_read_16bit_reg(BQ25756E_REG_IAC_DPM),
		.VAC_DPM          = bq25756e_read_16bit_reg(BQ25756E_REG_VAC_DPM),
		.IAC_REV          = bq25756e_read_16bit_reg(BQ25756E_REG_IAC_REV),
		.VAC_REV          = bq25756e_read_16bit_reg(BQ25756E_REG_VAC_REV),
		.IPRECHG          = bq25756e_read_16bit_reg(BQ25756E_REG_IPRECHG),
		.ITERM            = bq25756e_read_16bit_reg(BQ25756E_REG_ITERM),
		.VAC_MPP          = bq25756e_read_16bit_reg(BQ25756E_REG_VAC_MPP),

		.PRECHG_TERM_CTRL = bq25756e_read_reg(BQ25756E_REG_PRECHG_TERM_CTRL),
		.TIMER_CTRL       = bq25756e_read_reg(BQ25756E_REG_TIMER_CTRL),
		.THREE_STAGE_CTRL = bq25756e_read_reg(BQ25756E_REG_THREE_STAGE_CTRL),
		.CHARGER_CTRL     = bq25756e_read_reg(BQ25756E_REG_CHARGER_CTRL),
		.PIN_CTRL         = bq25756e_read_reg(BQ25756E_REG_PIN_CTRL),
		.PATH_REV_CTRL    = bq25756e_read_reg(BQ25756E_REG_PATH_REV_CTRL),
		.MPPT_CTRL        = bq25756e_read_reg(BQ25756E_REG_MPPT_CTRL),
		.TS_CHG_THRESH    = bq25756e_read_reg(BQ25756E_REG_TS_CHG_THRESH),
		.TS_CHG_BEHAVIOR  = bq25756e_read_reg(BQ25756E_REG_TS_CHG_BEHAVIOR),
		.TS_REV_THRESH    = bq25756e_read_reg(BQ25756E_REG_TS_REV_THRESH),
		.REV_UV_CTRL      = bq25756e_read_reg(BQ25756E_REG_REV_UV_CTRL),

		.STATUS_1         = bq25756e_read_reg(BQ25756E_REG_STATUS_1),
		.STATUS_2         = bq25756e_read_reg(BQ25756E_REG_STATUS_2),
		.STATUS_3         = bq25756e_read_reg(BQ25756E_REG_STATUS_3),
		.FAULT_STATUS     = bq25756e_read_reg(BQ25756E_REG_FAULT_STATUS),

		.FLAG_1           = bq25756e_read_reg(BQ25756E_REG_FLAG_1),
		.FLAG_2           = bq25756e_read_reg(BQ25756E_REG_FLAG_2),
		.FAULT_FLAG       = bq25756e_read_reg(BQ25756E_REG_FAULT_FLAG),

		.MASK_1           = bq25756e_read_reg(BQ25756E_REG_MASK_1),
		.MASK_2           = bq25756e_read_reg(BQ25756E_REG_MASK_2),
		.FAULT_MASK       = bq25756e_read_reg(BQ25756E_REG_FAULT_MASK),

		.ADC_CTRL         = bq25756e_read_reg(BQ25756E_REG_ADC_CTRL),
		.ADC_CHANNEL_CTRL = bq25756e_read_reg(BQ25756E_REG_ADC_CHANNEL_CTRL),
		.GATE_STRENGTH    = bq25756e_read_reg(BQ25756E_REG_GATE_STRENGTH),
		.DEAD_TIME        = bq25756e_read_reg(BQ25756E_REG_DEAD_TIME),
		.PART_INFO        = bq25756e_read_reg(BQ25756E_REG_PART_INFO),
		.IBAT_REV         = bq25756e_read_reg(BQ25756E_REG_IBAT_REV),
	};
	*out = prebrano;
}

uint8_t bq25756e_check(const bq25756e_r *kajje, const bq25756e_w *morabit)
{
    if (kajje == NULL || morabit == NULL)
        return 1;

    // 16-bit registri
    if (kajje->VFB_REG != morabit->VFB_REG) return 1;
    if (kajje->ICHG_REG != morabit->ICHG_REG) return 1;
    if (kajje->IAC_DPM != morabit->IAC_DPM) return 1;
    if (kajje->VAC_DPM != morabit->VAC_DPM) return 1;
    if (kajje->IAC_REV != morabit->IAC_REV) return 1;
    if (kajje->VAC_REV != morabit->VAC_REV) return 1;
    if (kajje->IPRECHG != morabit->IPRECHG) return 1;
    if (kajje->ITERM != morabit->ITERM) return 1;

    // Control registri
    if (kajje->PRECHG_TERM_CTRL != morabit->PRECHG_TERM_CTRL) return 1;
    if (kajje->TIMER_CTRL != morabit->TIMER_CTRL) return 1;
    if (kajje->CHARGER_CTRL != morabit->CHARGER_CTRL) return 1;
    if (kajje->PIN_CTRL != morabit->PIN_CTRL) return 1;
    if (kajje->PATH_REV_CTRL != morabit->PATH_REV_CTRL) return 1;
    if (kajje->MPPT_CTRL != morabit->MPPT_CTRL) return 1;
    if (kajje->TS_CHG_THRESH != morabit->TS_CHG_THRESH) return 1;
    if (kajje->TS_CHG_BEHAVIOR != morabit->TS_CHG_BEHAVIOR) return 1;
    if (kajje->TS_REV_THRESH != morabit->TS_REV_THRESH) return 1;
    if (kajje->REV_UV_CTRL != morabit->REV_UV_CTRL) return 1;

    // Interrupt maske
    if (kajje->MASK_1 != morabit->MASK_1) return 1;
    if (kajje->MASK_2 != morabit->MASK_2) return 1;
    if (kajje->FAULT_MASK != morabit->FAULT_MASK) return 1;

    // ADC setup, gate driver in ostalo
    if (kajje->ADC_CTRL != morabit->ADC_CTRL) return 1;
    if (kajje->ADC_CHANNEL_CTRL != morabit->ADC_CHANNEL_CTRL) return 1;
    if (kajje->GATE_STRENGTH != morabit->GATE_STRENGTH) return 1;
    if (kajje->DEAD_TIME != morabit->DEAD_TIME) return 1;
    if (kajje->IBAT_REV != morabit->IBAT_REV) return 1;

    return 0;
}

void bq25756e_write(bq25756e_w *zapis)
{
    if (zapis == NULL) {
        return;
    }

    /* najprej watchdog */
    bq25756e_write_reg(BQ25756E_REG_TIMER_CTRL,        zapis->TIMER_CTRL);

    /* omejitve (16-bit), preden se karkoli vklopi */
    bq25756e_write_16bit_reg(BQ25756E_REG_VFB_LIMIT,        zapis->VFB_REG);
    bq25756e_write_16bit_reg(BQ25756E_REG_ICHG_LIMIT,       zapis->ICHG_REG);
    bq25756e_write_16bit_reg(BQ25756E_REG_IAC_DPM,          zapis->IAC_DPM);
    bq25756e_write_16bit_reg(BQ25756E_REG_VAC_DPM,          zapis->VAC_DPM);
    bq25756e_write_16bit_reg(BQ25756E_REG_IAC_REV,          zapis->IAC_REV);
    bq25756e_write_16bit_reg(BQ25756E_REG_VAC_REV,          zapis->VAC_REV);
    bq25756e_write_16bit_reg(BQ25756E_REG_IPRECHG,          zapis->IPRECHG);
    bq25756e_write_16bit_reg(BQ25756E_REG_ITERM,            zapis->ITERM);

    /* nastavitve */
    bq25756e_write_reg(BQ25756E_REG_PRECHG_TERM_CTRL,  zapis->PRECHG_TERM_CTRL);
    bq25756e_write_reg(BQ25756E_REG_PIN_CTRL,          zapis->PIN_CTRL);
    bq25756e_write_reg(BQ25756E_REG_TS_CHG_THRESH,     zapis->TS_CHG_THRESH);
    bq25756e_write_reg(BQ25756E_REG_TS_CHG_BEHAVIOR,   zapis->TS_CHG_BEHAVIOR);
    bq25756e_write_reg(BQ25756E_REG_TS_REV_THRESH,     zapis->TS_REV_THRESH);
    bq25756e_write_reg(BQ25756E_REG_REV_UV_CTRL,       zapis->REV_UV_CTRL);
    bq25756e_write_reg(BQ25756E_REG_IBAT_REV,          zapis->IBAT_REV);
    bq25756e_write_reg(BQ25756E_REG_GATE_STRENGTH,     zapis->GATE_STRENGTH);
    bq25756e_write_reg(BQ25756E_REG_DEAD_TIME,         zapis->DEAD_TIME);
    bq25756e_write_reg(BQ25756E_REG_MASK_1,            zapis->MASK_1);
    bq25756e_write_reg(BQ25756E_REG_MASK_2,            zapis->MASK_2);
    bq25756e_write_reg(BQ25756E_REG_FAULT_MASK,        zapis->FAULT_MASK);

    /* Dokler je MPPT vklopljen, čip ignorira pisanje v ADC_CTRL,
     * zato ga začasno izklopimo. */
    bq25756e_modify_reg(BQ25756E_REG_MPPT_CTRL, BQ25756E_EN_MPPT, false);
    if (bq25756e_get_last_status() != HAL_OK) return;
    bq25756e_write_reg(BQ25756E_REG_ADC_CHANNEL_CTRL,  zapis->ADC_CHANNEL_CTRL);
    bq25756e_write_reg(BQ25756E_REG_ADC_CTRL,          zapis->ADC_CTRL);
    bq25756e_write_reg(BQ25756E_REG_MPPT_CTRL,         zapis->MPPT_CTRL);

    /* vklopi na koncu; REG_RST izpustimo, da ne ponastavi vsega */
    bq25756e_write_reg(BQ25756E_REG_PATH_REV_CTRL,
          (uint8_t)(zapis->PATH_REV_CTRL & ~BQ25756E_REG_RST));
    bq25756e_write_reg(BQ25756E_REG_CHARGER_CTRL,      zapis->CHARGER_CTRL);
}
