/**
 * bq25756e.h - I2C register driver for the TI BQ25756E charge controller
 * Target: STM32G4 HAL (STM32G483), STM32CubeIDE.  Datasheet: SLUSFF4A.
 *
 * Usage notes
 *  - Call bq25756e_init() after MX_I2Cx_Init().
 *  - All calls are blocking. Do not call them from interrupts.
 *  - Not thread safe. With an RTOS, protect the calls with a mutex.
 *  - 16-bit registers are little-endian and are always moved in one transfer.
 *  - After every read/write/modify, bq25756e_get_last_status() tells you
 *    whether it worked. A failed read returns all ones.
 *  - Any register write starts the chip's watchdog (40 s by default). See
 *    BQ25756E_WD_RST and BQ25756E_WATCHDOG below.
 */
#ifndef BQ25756E_H
#define BQ25756E_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>
#include "stm32g4xx_hal.h"

/* 7-bit address (the driver shifts it for HAL) */
#ifndef BQ25756E_I2C_ADDR
#define BQ25756E_I2C_ADDR           0x6AU
#endif
#ifndef BQ25756E_I2C_TIMEOUT_MS
#define BQ25756E_I2C_TIMEOUT_MS     100U
#endif
#ifndef BQ25756E_I2C_TRIALS
#define BQ25756E_I2C_TRIALS         3U
#endif

/* ---------------- 16-bit registers (use the _16bit_ functions) ---------- */
#define BQ25756E_REG_VFB_LIMIT          0x00U  /* [4:0]  mV = 1504 + 2*code  */
#define BQ25756E_REG_ICHG_LIMIT         0x02U  /* [10:2] 50 mA/LSB           */
#define BQ25756E_REG_IAC_DPM            0x06U  /* [10:2] 50 mA/LSB           */
#define BQ25756E_REG_VAC_DPM            0x08U  /* [13:2] 20 mV/LSB           */
#define BQ25756E_REG_IAC_REV            0x0AU  /* [10:2] 50 mA/LSB           */
#define BQ25756E_REG_VAC_REV            0x0CU  /* [13:2] 20 mV/LSB           */
#define BQ25756E_REG_IPRECHG            0x10U  /* [9:2]  50 mA/LSB           */
#define BQ25756E_REG_ITERM              0x12U  /* [9:2]  50 mA/LSB           */
#define BQ25756E_REG_VAC_MPP            0x1FU  /* [13:2] 20 mV/LSB, RO       */
#define BQ25756E_REG_IAC_ADC            0x2DU  /* int16, 0.8 mA/LSB          */
#define BQ25756E_REG_IBAT_ADC           0x2FU  /* int16, 2 mA/LSB            */
#define BQ25756E_REG_VAC_ADC            0x31U  /* 2 mV/LSB                   */
#define BQ25756E_REG_VBAT_ADC           0x33U  /* 2 mV/LSB                   */
#define BQ25756E_REG_TS_ADC             0x37U  /* 0.09765625 % of REGN/LSB   */
#define BQ25756E_REG_VFB_ADC            0x39U  /* 1 mV/LSB                   */
/* Current values assume 5 mOhm sense resistors. */

/* ---------------- 8-bit registers --------------------------------------- */
#define BQ25756E_REG_PRECHG_TERM_CTRL   0x14U
#define BQ25756E_REG_TIMER_CTRL         0x15U
#define BQ25756E_REG_THREE_STAGE_CTRL   0x16U  /* all bits reserved */
#define BQ25756E_REG_CHARGER_CTRL       0x17U
#define BQ25756E_REG_PIN_CTRL           0x18U
#define BQ25756E_REG_PATH_REV_CTRL      0x19U
#define BQ25756E_REG_MPPT_CTRL          0x1AU
#define BQ25756E_REG_TS_CHG_THRESH      0x1BU
#define BQ25756E_REG_TS_CHG_BEHAVIOR    0x1CU
#define BQ25756E_REG_TS_REV_THRESH      0x1DU
#define BQ25756E_REG_REV_UV_CTRL        0x1EU
#define BQ25756E_REG_STATUS_1           0x21U
#define BQ25756E_REG_STATUS_2           0x22U
#define BQ25756E_REG_STATUS_3           0x23U
#define BQ25756E_REG_FAULT_STATUS       0x24U
#define BQ25756E_REG_FLAG_1             0x25U  /* cleared on read */
#define BQ25756E_REG_FLAG_2             0x26U  /* cleared on read */
#define BQ25756E_REG_FAULT_FLAG         0x27U  /* cleared on read */
#define BQ25756E_REG_MASK_1             0x28U
#define BQ25756E_REG_MASK_2             0x29U
#define BQ25756E_REG_FAULT_MASK         0x2AU
#define BQ25756E_REG_ADC_CTRL           0x2BU
#define BQ25756E_REG_ADC_CHANNEL_CTRL   0x2CU
#define BQ25756E_REG_GATE_STRENGTH      0x3BU
#define BQ25756E_REG_DEAD_TIME          0x3CU
#define BQ25756E_REG_PART_INFO          0x3DU
#define BQ25756E_REG_IBAT_REV           0x62U

/* ---------------- Commonly used bit masks ------------------------------- */
/* 16-bit registers, for bq25756e_write_16bit_field() */
#define BQ25756E_VFB_REG                0x001FU  /* 0x00 */
#define BQ25756E_ICHG_REG               0x07FCU  /* 0x02 */
#define BQ25756E_IAC_DPM                0x07FCU  /* 0x06 */
#define BQ25756E_VAC_DPM                0x3FFCU  /* 0x08 */
#define BQ25756E_IAC_REV                0x07FCU  /* 0x0A */
#define BQ25756E_VAC_REV                0x3FFCU  /* 0x0C */
#define BQ25756E_IPRECHG                0x03FCU  /* 0x10 */
#define BQ25756E_ITERM                  0x03FCU  /* 0x12 */
/* 0x14 */
#define BQ25756E_EN_TERM                0x08U
#define BQ25756E_VBAT_LOWV              0x06U
#define BQ25756E_EN_PRECHG              0x01U
/* 0x15 */
#define BQ25756E_TOPOFF_TMR             0xC0U
#define BQ25756E_WATCHDOG               0x30U  /* 0=off 1=40s 2=80s 3=160s */
#define BQ25756E_EN_CHG_TMR             0x08U
#define BQ25756E_CHG_TMR                0x06U
#define BQ25756E_EN_TMR2X               0x01U
/* 0x17 */
#define BQ25756E_VRECHG                 0xC0U
#define BQ25756E_WD_RST                 0x20U
#define BQ25756E_DIS_CE_PIN             0x10U
#define BQ25756E_EN_CHG_BIT_RESET_BEHAVIOR 0x08U
#define BQ25756E_EN_HIZ                 0x04U
#define BQ25756E_EN_IBAT_LOAD           0x02U
#define BQ25756E_EN_CHG                 0x01U
/* 0x18 */
#define BQ25756E_EN_ICHG_PIN            0x80U
#define BQ25756E_EN_ILIM_HIZ_PIN        0x40U
#define BQ25756E_DIS_PG_PIN             0x20U
#define BQ25756E_DIS_STAT_PINS          0x10U
/* 0x19 */
#define BQ25756E_REG_RST                0x80U  /* bit (not address): reset all */
#define BQ25756E_EN_IAC_LOAD            0x40U
#define BQ25756E_EN_PFM                 0x20U
#define BQ25756E_EN_REV                 0x01U
/* 0x1A */
#define BQ25756E_FORCE_SWEEP            0x80U
#define BQ25756E_FULL_SWEEP_TMR         0x06U
#define BQ25756E_EN_MPPT                0x01U
/* 0x21 */
#define BQ25756E_WD_STAT                0x08U
#define BQ25756E_CHARGE_STAT            0x07U
/* 0x22 */
#define BQ25756E_PG_STAT                0x80U
#define BQ25756E_TS_STAT                0x70U
#define BQ25756E_MPPT_STAT              0x03U
/* 0x2B */
#define BQ25756E_ADC_EN                 0x80U
#define BQ25756E_ADC_RATE               0x40U  /* 1 = one-shot */
#define BQ25756E_ADC_SAMPLE             0x30U
#define BQ25756E_ADC_AVG                0x08U
#define BQ25756E_ADC_AVG_INIT           0x04U
/* 0x3D */
#define BQ25756E_PART_NUM               0x78U
#define BQ25756E_DEV_REV                0x07U

//strukta za registre
//branje
typedef struct {
	//ADC-ji
	uint16_t IAC_ADC;
	uint16_t IBAT_ADC;
	uint16_t VAC_ADC;
	uint16_t VBAT_ADC;
	uint16_t VFB_ADC;

	//Debugiranje

	/* limits (16-bit) */
	uint16_t VFB_REG;            /* 0x00 */
	uint16_t ICHG_REG;           /* 0x02 */
	uint16_t IAC_DPM;            /* 0x06 */
	uint16_t VAC_DPM;            /* 0x08 */
	uint16_t IAC_REV;            /* 0x0A */
	uint16_t VAC_REV;            /* 0x0C */
	uint16_t IPRECHG;            /* 0x10 */
	uint16_t ITERM;              /* 0x12 */
	uint16_t VAC_MPP;            /* 0x1F */
	/* control */
	uint8_t  PRECHG_TERM_CTRL;   /* 0x14 */
	uint8_t  TIMER_CTRL;         /* 0x15 */
	uint8_t  THREE_STAGE_CTRL;   /* 0x16 */
	uint8_t  CHARGER_CTRL;       /* 0x17 */
	uint8_t  PIN_CTRL;           /* 0x18 */
	uint8_t  PATH_REV_CTRL;      /* 0x19 */
	uint8_t  MPPT_CTRL;          /* 0x1A */
	uint8_t  TS_CHG_THRESH;      /* 0x1B */
	uint8_t  TS_CHG_BEHAVIOR;    /* 0x1C */
	uint8_t  TS_REV_THRESH;      /* 0x1D */
	uint8_t  REV_UV_CTRL;        /* 0x1E */
	/* status */
	uint8_t  STATUS_1;           /* 0x21 */
	uint8_t  STATUS_2;           /* 0x22 */
	uint8_t  STATUS_3;           /* 0x23 */
	uint8_t  FAULT_STATUS;       /* 0x24 */
	/* flags (cleared when read) */
	uint8_t  FLAG_1;             /* 0x25 */
	uint8_t  FLAG_2;             /* 0x26 */
	uint8_t  FAULT_FLAG;         /* 0x27 */
	/* interrupt masks */
	uint8_t  MASK_1;             /* 0x28 */
	uint8_t  MASK_2;             /* 0x29 */
	uint8_t  FAULT_MASK;         /* 0x2A */
	/* ADC setup, gate driver, other */
	uint8_t  ADC_CTRL;           /* 0x2B */
	uint8_t  ADC_CHANNEL_CTRL;   /* 0x2C */
	uint8_t  GATE_STRENGTH;      /* 0x3B */
	uint8_t  DEAD_TIME;          /* 0x3C */
	uint8_t  PART_INFO;          /* 0x3D */
	uint8_t  IBAT_REV;           /* 0x62 */

} bq25756e_r;
//zapis
typedef struct {
    /* limits (16-bit) */
    uint16_t VFB_REG;            /* 0x00 */
    uint16_t ICHG_REG;           /* 0x02 */
    uint16_t IAC_DPM;            /* 0x06 */
    uint16_t VAC_DPM;            /* 0x08 */
    uint16_t IAC_REV;            /* 0x0A */
    uint16_t VAC_REV;            /* 0x0C */
    uint16_t IPRECHG;            /* 0x10 */
    uint16_t ITERM;              /* 0x12 */

    /* control */
    uint8_t  PRECHG_TERM_CTRL;   /* 0x14 */
    uint8_t  TIMER_CTRL;         /* 0x15 */
    uint8_t  CHARGER_CTRL;       /* 0x17 */
    uint8_t  PIN_CTRL;           /* 0x18 */
    uint8_t  PATH_REV_CTRL;      /* 0x19 */
    uint8_t  MPPT_CTRL;          /* 0x1A */
    uint8_t  TS_CHG_THRESH;      /* 0x1B */
    uint8_t  TS_CHG_BEHAVIOR;    /* 0x1C */
    uint8_t  TS_REV_THRESH;      /* 0x1D */
    uint8_t  REV_UV_CTRL;        /* 0x1E */

    /* interrupt masks */
    uint8_t  MASK_1;             /* 0x28 */
    uint8_t  MASK_2;             /* 0x29 */
    uint8_t  FAULT_MASK;         /* 0x2A */

    /* ADC setup, gate driver, other */
    uint8_t  ADC_CTRL;           /* 0x2B */
    uint8_t  ADC_CHANNEL_CTRL;   /* 0x2C */
    uint8_t  GATE_STRENGTH;      /* 0x3B */
    uint8_t  DEAD_TIME;          /* 0x3C */
    uint8_t  IBAT_REV;           /* 0x62 */

} bq25756e_w;




/* ---------------- Setup and link ---------------------------------------- */
/** Store the I2C handle and check that the chip ACKs its address. */
HAL_StatusTypeDef bq25756e_init(I2C_HandleTypeDef *hi2c);

/** HAL_I2C_DeInit() + HAL_I2C_Init() on the stored handle. */
HAL_StatusTypeDef bq25756e_reinit_i2c(void);

/** true if the chip ACKs its address. */
bool bq25756e_is_connected(void);

/** Result of the latest register access, init or reinit. */
HAL_StatusTypeDef bq25756e_get_last_status(void);

/* ---------------- 8-bit access ------------------------------------------ */
uint8_t bq25756e_read_reg(uint8_t reg);
void    bq25756e_write_reg(uint8_t reg, uint8_t data);
/** set = true sets every bit in mask, false clears them. */
void    bq25756e_modify_reg(uint8_t reg, uint8_t mask, bool set);
/** Write a multi-bit field. value is right-aligned: (WATCHDOG, 2) = 80 s. */
void    bq25756e_write_field(uint8_t reg, uint8_t mask, uint8_t value);

/* ---------------- 16-bit access ----------------------------------------- */
uint16_t bq25756e_read_16bit_reg(uint8_t reg);
void     bq25756e_write_16bit_reg(uint8_t reg, uint16_t data);
void     bq25756e_modify_16bit_reg(uint8_t reg, uint16_t mask, bool set);
void     bq25756e_write_16bit_field(uint8_t reg, uint16_t mask, uint16_t value);

//funkcije za celoten čip
void bq25756e_read(bq25756e_r *out);
uint8_t bq25756e_check(const bq25756e_r *kajje, const bq25756e_w *morabit);
void bq25756e_write(bq25756e_w *zapis);

#ifdef __cplusplus
}
#endif

#endif /* BQ25756E_H */
