/**
 * @file bq25756e.h
 * @brief BQ25756E battery charge controller driver, register definitions, and configuration.
 *
 * Pure-C driver for the TI BQ25756E buck-boost battery charger via I2C.
 * Supports Arduino/ESP32 (Wire shim) and STM32 (HAL) platforms.
 *
 * Usage:
 *   1. Declare a BQ25756E_Handle with bq25756e_init_handle().
 *   2. Fill a BQ25756E_Config and call bq25756e_init().
 *   3. Use the getter/setter functions, passing the handle pointer.
 *
 * @see https://www.ti.com/product/BQ25756E
 * @copyright Copyright (c) 2026 Theo Heng
 * @license MIT License. See LICENSE file for details.
 */

#ifndef BQ25756E_H
#define BQ25756E_H

#include "bq25756e_platform_config.h"
#include "bq25756e_platform_i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════
 *  REGISTER ADDRESSES
 * ════════════════════════════════════════════════════════════ */
#define BQ25756E_REG_CHARGE_VOLTAGE_LIMIT                   0x00
#define BQ25756E_REG_CHARGE_CURRENT_LIMIT                   0x02
#define BQ25756E_REG_INPUT_CURRENT_DPM_LIMIT                0x06
#define BQ25756E_REG_INPUT_VOLTAGE_DPM_LIMIT                0x08
#define BQ25756E_REG_REVERSE_MODE_INPUT_CURRENT_LIMIT       0x0A
#define BQ25756E_REG_REVERSE_MODE_INPUT_VOLTAGE_LIMIT       0x0C
#define BQ25756E_REG_PRECHARGE_CURRENT_LIMIT                0x10
#define BQ25756E_REG_TERMINATION_CURRENT_LIMIT              0x12
#define BQ25756E_REG_PRECHARGE_TERMINATION_CONTROL          0x14
#define BQ25756E_REG_TIMER_CONTROL                          0x15
#define BQ25756E_REG_THREE_STAGE_CHARGE_CONTROL             0x16
#define BQ25756E_REG_CHARGER_CONTROL                        0x17
#define BQ25756E_REG_PIN_CONTROL                            0x18
#define BQ25756E_REG_POWER_PATH_REVERSE_MODE_CONTROL        0x19
#define BQ25756E_REG_MPPT_CONTROL                           0x1A
#define BQ25756E_REG_TS_CHARGING_THRESHOLD_CONTROL          0x1B
#define BQ25756E_REG_TS_CHARGING_REGION_BEHAVIOR_CONTROL    0x1C
#define BQ25756E_REG_TS_REVERSE_MODE_THRESHOLD_CONTROL      0x1D
#define BQ25756E_REG_REVERSE_UNDERVOLTAGE_CONTROL           0x1E
#define BQ25756E_REG_VAC_MAX_POWER_POINT_DETECTED           0x1F
#define BQ25756E_REG_CHARGER_STATUS_1                       0x21
#define BQ25756E_REG_CHARGER_STATUS_2                       0x22
#define BQ25756E_REG_CHARGER_STATUS_3                       0x23
#define BQ25756E_REG_FAULT_STATUS                           0x24
#define BQ25756E_REG_CHARGER_FLAG_1                         0x25
#define BQ25756E_REG_CHARGER_FLAG_2                         0x26
#define BQ25756E_REG_FAULT_FLAG                             0x27
#define BQ25756E_REG_CHARGER_MASK_1                         0x28
#define BQ25756E_REG_CHARGER_MASK_2                         0x29
#define BQ25756E_REG_FAULT_MASK                             0x2A
#define BQ25756E_REG_ADC_CONTROL                            0x2B
#define BQ25756E_REG_ADC_CHANNEL_CONTROL                    0x2C
#define BQ25756E_REG_IAC_ADC                                0x2D
#define BQ25756E_REG_IBAT_ADC                               0x2F
#define BQ25756E_REG_VAC_ADC                                0x31
#define BQ25756E_REG_VBAT_ADC                               0x33
#define BQ25756E_REG_TS_ADC                                 0x37
#define BQ25756E_REG_VFB_ADC                                0x39
#define BQ25756E_REG_GATE_DRIVER_STRENGTH_CONTROL           0x3B
#define BQ25756E_REG_GATE_DRIVER_DEAD_TIME_CONTROL          0x3C
#define BQ25756E_REG_PART_INFORMATION                       0x3D
#define BQ25756E_REG_REVERSE_MODE_BATTERY_DISCHARGE_CURRENT 0x62

/* ════════════════════════════════════════════════════════════
 *  BIT MASKS
 * ════════════════════════════════════════════════════════════ */

/* REG_CHARGE_VOLTAGE_LIMIT (0x00) */
#define BQ25756E_CHG_VOLTAGE_LIMIT           0x1F   /* Bit 4-0: FB Voltage Regulation Limit
                                                       POR: 1536mV (10h)
                                                       Range: 1504-1566mV, Step: 2mV, Offset: 1504mV */

/* REG_CHARGE_CURRENT_LIMIT (0x02) */
#define BQ25756E_CHG_CURRENT_LIMIT           0x07FC /* Bit 10-2: Fast Charge Current Regulation Limit
                                                       POR: 20000mA (190h), Range: 400-20000mA, Step: 50mA */

/* REG_INPUT_CURRENT_DPM_LIMIT (0x06) */
#define BQ25756E_INPUT_CURRENT_DPM_LIMIT     0x07FC /* Bit 10-2: Input Current DPM Regulation Limit
                                                       POR: 20000mA (190h), Range: 400-20000mA, Step: 50mA */

/* REG_INPUT_VOLTAGE_DPM_LIMIT (0x08) */
#define BQ25756E_INPUT_VOLTAGE_DPM_LIMIT     0x3FFC /* Bit 13-2: Input Voltage Regulation Limit
                                                       POR: 4200mV (D2h), Range: 4200-36000mV, Step: 20mV */

/* REG_REVERSE_MODE_INPUT_CURRENT_LIMIT (0x0A) */
#define BQ25756E_REVERSE_MODE_INPUT_CURRENT_LIMIT 0x07FC /* Bit 10-2: Range: 400-20000mA, Step: 50mA */

/* REG_REVERSE_MODE_INPUT_VOLTAGE_LIMIT (0x0C) */
#define BQ25756E_REVERSE_MODE_INPUT_VOLTAGE_LIMIT 0x3FFC /* Bit 13-2: Range: 3300-36000mV, Step: 20mV */

/* REG_PRECHARGE_CURRENT_LIMIT (0x10) */
#define BQ25756E_PRECHARGE_CURRENT_LIMIT     0x03FC /* Bit 9-2: Range: 250-10000mA, Step: 50mA */

/* REG_TERMINATION_CURRENT_LIMIT (0x12) */
#define BQ25756E_TERMINATION_CURRENT_LIMIT   0x03FC /* Bit 9-2: Range: 250-10000mA, Step: 50mA */

/* REG_PRECHARGE_TERMINATION_CONTROL (0x14) */
#define BQ25756E_PRECHARGE_TERMINATION_CONTROL 0x0F
#define BQ25756E_EN_TERM                     0x08   /* Bit 3: Enable termination */
#define BQ25756E_VBAT_LOWV                   0x06   /* Bit 2-1: PRECHG→FASTCHG threshold */
#define BQ25756E_EN_PRECHG                   0x01   /* Bit 0: Enable pre-charge */

/* REG_TIMER_CONTROL (0x15) */
#define BQ25756E_TIMER_CONTROL               0xFF
#define BQ25756E_TIMER_CONTROL_TOPOFF_TMR    0xC0   /* Bits 7:6: Top-off timer */
#define BQ25756E_TIMER_CONTROL_WATCHDOG      0x30   /* Bits 5:4: Watchdog timer */
#define BQ25756E_TIMER_CONTROL_EN_CHG_TMR    0x08   /* Bit 3: Enable charge safety timer */
#define BQ25756E_TIMER_CONTROL_CHG_TMR       0x06   /* Bits 2:1: Charge safety timer duration */
#define BQ25756E_TIMER_CONTROL_EN_TMR2X      0x01   /* Bit 0: Slow timer 2x in DPM */

/* REG_THREE_STAGE_CHARGE_CONTROL (0x16) */
#define BQ25756E_THREE_STAGE_CHARGE_CONTROL_CV_TMR  0x0F   /* Bits 3:0: CV timer */

/* REG_CHARGER_CONTROL (0x17) */
#define BQ25756E_CHARGER_CONTROL_VRECHG          0xC0   /* Bits 7:6: Auto-recharge threshold */
#define BQ25756E_CHARGER_CONTROL_WD_RST          0x20   /* Bit 5: Watchdog reset (auto-clear) */
#define BQ25756E_CHARGER_CONTROL_DIS_CE_PIN      0x10   /* Bit 4: /CE pin disable */
#define BQ25756E_CHARGER_CONTROL_EN_CHG_BIT_RST  0x08   /* Bit 3: EN_CHG on WD expiry */
#define BQ25756E_CHARGER_CONTROL_EN_HIZ          0x04   /* Bit 2: HIZ mode */
#define BQ25756E_CHARGER_CONTROL_EN_IBAT_LOAD    0x02   /* Bit 1: Battery load enable */
#define BQ25756E_CHARGER_CONTROL_EN_CHG          0x01   /* Bit 0: Charge enable */

/* REG_PIN_CONTROL (0x18) */
#define BQ25756E_PIN_CONTROL                     0xFF
#define BQ25756E_PIN_CONTROL_EN_ICHG_PIN         0x80   /* Bit 7: ICHG pin enable */
#define BQ25756E_PIN_CONTROL_EN_ILIM_HIZ_PIN     0x40   /* Bit 6: ILIM_HIZ pin enable */
#define BQ25756E_PIN_CONTROL_DIS_PG_PIN          0x20   /* Bit 5: PG pin disable */
#define BQ25756E_PIN_CONTROL_DIS_STAT_PINS       0x10   /* Bit 4: STAT pins disable */
#define BQ25756E_PIN_CONTROL_FORCE_STAT4_ON      0x08   /* Bit 3 */
#define BQ25756E_PIN_CONTROL_FORCE_STAT3_ON      0x04   /* Bit 2 */
#define BQ25756E_PIN_CONTROL_FORCE_STAT2_ON      0x02   /* Bit 1 */
#define BQ25756E_PIN_CONTROL_FORCE_STAT1_ON      0x01   /* Bit 0 */

/* REG_POWER_PATH_REVERSE_MODE_CONTROL (0x19) */
#define BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL             0xE1
#define BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_REG_RST     0x80   /* Bit 7: Register reset (auto-clear) */
#define BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_EN_IAC_LOAD 0x40   /* Bit 6: VAC load enable */
#define BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_EN_PFM      0x20   /* Bit 5: PFM mode */
#define BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_EN_REV      0x01   /* Bit 0: Reverse mode */

/* REG_MPPT_CONTROL (0x1A) */
#define BQ25756E_MPPT_CONTROL                      0x87
#define BQ25756E_MPPT_CONTROL_FORCE_SWEEP          0x80   /* Bit 7: Force full panel sweep */
#define BQ25756E_MPPT_CONTROL_FULL_SWEEP_TMR_MASK  0x06   /* Bits 2:1: Sweep timer */
#define BQ25756E_MPPT_CONTROL_EN_MPPT              0x01   /* Bit 0: MPPT enable */

/* REG_TS_CHARGING_THRESHOLD_CONTROL (0x1B) */
#define BQ25756E_TS_CHARGING_THRESHOLD_TS_T5  0xC0
#define BQ25756E_TS_CHARGING_THRESHOLD_TS_T3  0x30
#define BQ25756E_TS_CHARGING_THRESHOLD_TS_T2  0x0C
#define BQ25756E_TS_CHARGING_THRESHOLD_TS_T1  0x03

/* REG_TS_CHARGING_REGION_BEHAVIOR_CONTROL (0x1C) */
#define BQ25756E_TS_CHARGING_REGION_BEHAVIOR                   0x7F
#define BQ25756E_TS_CHARGING_REGION_BEHAVIOR_JEITA_VSET_MASK   0x60
#define BQ25756E_TS_CHARGING_REGION_BEHAVIOR_JEITA_ISETH       0x10
#define BQ25756E_TS_CHARGING_REGION_BEHAVIOR_JEITA_ISETC_MASK  0x0C
#define BQ25756E_TS_CHARGING_REGION_BEHAVIOR_EN_JEITA          0x02
#define BQ25756E_TS_CHARGING_REGION_BEHAVIOR_EN_TS             0x01

/* REG_TS_REVERSE_MODE_THRESHOLD_CONTROL (0x1D) */
#define BQ25756E_TS_REVERSE_MODE_THRESHOLD_CONTROL   0xE0
#define BQ25756E_TS_REVERSE_MODE_THRESHOLD_BHOT_MASK 0xC0
#define BQ25756E_TS_REVERSE_MODE_THRESHOLD_BCOLD     0x20

/* REG_REVERSE_UNDERVOLTAGE_CONTROL (0x1E) */
#define BQ25756E_REVERSE_UNDERVOLTAGE_SYSREV_UV  0x20

/* REG_VAC_MAX_POWER_POINT_DETECTED (0x1F) */
#define BQ25756E_VAC_MAX_POWER_POINT_DETECTED_MASK  0x3FFC

/* REG_CHARGER_STATUS_1 (0x21) */
#define BQ25756E_CHG_STATUS_1_ADC_DONE_STAT   0x80
#define BQ25756E_CHG_STATUS_1_IAC_DPM_STAT    0x40
#define BQ25756E_CHG_STATUS_1_VAC_DPM_STAT    0x20
#define BQ25756E_CHG_STATUS_1_WD_STAT         0x08
#define BQ25756E_CHG_STATUS_1_CHARGE_STAT_2   0x07   /* Bits 2:0: Charge cycle status */

/* REG_CHARGER_STATUS_2 (0x22) */
#define BQ25756E_CHG_STATUS_2_PG_STAT         0x80
#define BQ25756E_CHG_STATUS_2_TS_STAT         0x70
#define BQ25756E_CHG_STATUS_2_MPPT_STAT       0x03

/* REG_CHARGER_STATUS_3 (0x23) */
#define BQ25756E_CHG_STATUS_3_FSW_SYNC_STAT    0x30
#define BQ25756E_CHG_STATUS_3_CV_TMR_STAT      0x08
#define BQ25756E_CHG_STATUS_3_REVERSE_STAT     0x04

/* REG_FAULT_STATUS (0x24) */
#define BQ25756E_FAULT_STATUS_VAC_UV_FLAG       0x80
#define BQ25756E_FAULT_STATUS_VAC_OV_FLAG       0x40
#define BQ25756E_FAULT_STATUS_IBAT_OCP_FLAG     0x20
#define BQ25756E_FAULT_STATUS_VBAT_OV_FLAG      0x10
#define BQ25756E_FAULT_STATUS_TSHUT_FLAG        0x08
#define BQ25756E_FAULT_STATUS_CHG_TMR_FLAG      0x04
#define BQ25756E_FAULT_STATUS_DRV_OKZ_FLAG      0x02

/* REG_CHARGER_FLAG_1 (0x25) */
#define BQ25756E_CHARGER_FLAG_ADC_DONE    0x80
#define BQ25756E_CHARGER_FLAG_IAC_DPM     0x40
#define BQ25756E_CHARGER_FLAG_VAC_DPM     0x20
#define BQ25756E_CHARGER_FLAG_WD          0x08
#define BQ25756E_CHARGER_FLAG_CV_TMR      0x02
#define BQ25756E_CHARGER_FLAG_CHARGE      0x01

/* REG_CHARGER_FLAG_2 (0x26) */
#define BQ25756E_CHARGER_FLAG2_PG         0x80
#define BQ25756E_CHARGER_FLAG2_TS         0x10
#define BQ25756E_CHARGER_FLAG2_REVERSE    0x08
#define BQ25756E_CHARGER_FLAG2_FSW_SYNC   0x02
#define BQ25756E_CHARGER_FLAG2_MPPT       0x01

/* REG_FAULT_FLAG (0x27) */
#define BQ25756E_FAULT_FLAG_VAC_UV    0x80
#define BQ25756E_FAULT_FLAG_VAC_OV    0x40
#define BQ25756E_FAULT_FLAG_IBAT_OCP  0x20
#define BQ25756E_FAULT_FLAG_VBAT_OV   0x10
#define BQ25756E_FAULT_FLAG_TSHUT     0x08
#define BQ25756E_FAULT_FLAG_CHG_TMR   0x04
#define BQ25756E_FAULT_FLAG_DRV_OKZ   0x02

/* REG_CHARGER_MASK_1 (0x28) */
#define BQ25756E_CHARGER_MASK1_ADC_DONE   0x80
#define BQ25756E_CHARGER_MASK1_IAC_DPM    0x40
#define BQ25756E_CHARGER_MASK1_VAC_DPM    0x20
#define BQ25756E_CHARGER_MASK1_WD         0x08
#define BQ25756E_CHARGER_MASK1_CV_TMR     0x02
#define BQ25756E_CHARGER_MASK1_CHARGE     0x01

/* REG_CHARGER_MASK_2 (0x29) */
#define BQ25756E_CHARGER_MASK2_PG         0x80
#define BQ25756E_CHARGER_MASK2_TS         0x10
#define BQ25756E_CHARGER_MASK2_REVERSE    0x08
#define BQ25756E_CHARGER_MASK2_FSW_SYNC   0x02
#define BQ25756E_CHARGER_MASK2_MPPT       0x01

/* REG_FAULT_MASK (0x2A) */
#define BQ25756E_FAULT_MASK_VAC_UV    0x80
#define BQ25756E_FAULT_MASK_VAC_OV    0x40
#define BQ25756E_FAULT_MASK_IBAT_OCP  0x20
#define BQ25756E_FAULT_MASK_VBAT_OV   0x10
#define BQ25756E_FAULT_MASK_TSHUT     0x08
#define BQ25756E_FAULT_MASK_CHG_TMR   0x04
#define BQ25756E_FAULT_MASK_DRV_OKZ   0x02

/* REG_ADC_CONTROL (0x2B) */
#define BQ25756E_ADC_CONTROL_ADC_EN       0x80
#define BQ25756E_ADC_CONTROL_ADC_RATE     0x40
#define BQ25756E_ADC_CONTROL_ADC_SAMPLE   0x30
#define BQ25756E_ADC_CONTROL_ADC_AVG      0x08
#define BQ25756E_ADC_CONTROL_ADC_AVG_INIT 0x04

/* REG_ADC_CHANNEL_CONTROL (0x2C) */
#define BQ25756E_ADC_CHANNEL_IAC_ADC_DIS   0x80
#define BQ25756E_ADC_CHANNEL_IBAT_ADC_DIS  0x40
#define BQ25756E_ADC_CHANNEL_VAC_ADC_DIS   0x20
#define BQ25756E_ADC_CHANNEL_VBAT_ADC_DIS  0x10
#define BQ25756E_ADC_CHANNEL_TS_ADC_DIS    0x04
#define BQ25756E_ADC_CHANNEL_VFB_ADC_DIS   0x02

/* REG_IAC_ADC (0x2D) */
#define BQ25756E_IAC_ADC_MASK  0xFFFF   /* 2s complement, Step: 0.8 mA */

/* REG_IBAT_ADC (0x2F) */
#define BQ25756E_IBAT_ADC_MASK  0xFFFF  /* 2s complement, Step: 2 mA */

/* REG_VAC_ADC (0x31) */
#define BQ25756E_VAC_ADC_MASK  0xFFFF   /* Unsigned, Range: 0-60000 mV, Step: 2 mV */

/* REG_VBAT_ADC (0x33) */
#define BQ25756E_VBAT_ADC_MASK  0xFFFF  /* Unsigned, Range: 0-60000 mV, Step: 2 mV */

/* REG_TS_ADC (0x37) */
#define BQ25756E_TS_ADC_MASK  0xFFFF    /* Unsigned % of REGN, Step: 0.09765625 % */

/* REG_VFB_ADC (0x39) */
#define BQ25756E_VFB_ADC_MASK  0xFFFF   /* Unsigned mV, Range: 0-2047 mV, Step: 1 mV */

/* REG_GATE_DRIVER_STRENGTH_CONTROL (0x3B) */
#define BQ25756E_BOOST_HS_DRV  0xC0
#define BQ25756E_BUCK_HS_DRV   0x30
#define BQ25756E_BOOST_LS_DRV  0x0C
#define BQ25756E_BUCK_LS_DRV   0x03

/* REG_GATE_DRIVER_DEAD_TIME_CONTROL (0x3C) */
#define BQ25756E_BOOST_DEAD_TIME_CONTROL  0x0F
#define BQ25756E_BOOST_DEAD_TIME          0x0C
#define BQ25756E_BUCK_DEAD_TIME           0x03

/* REG_PART_INFORMATION (0x3D) */
#define BQ25756E_PART_INFO  0x7F
#define BQ25756E_PART_NUM   0x78
#define BQ25756E_DEV_REV    0x07

/* REG_REVERSE_MODE_BATTERY_DISCHARGE_CURRENT (0x62) */
#define BQ25756E_IBAT_REV_CONTROL           0xC2
#define BQ25756E_IBAT_REV                   0xC0
#define BQ25756E_EN_CONV_FAST_TRANSIENT     0x02

/* ════════════════════════════════════════════════════════════
 *  CONFIGURATION STRUCTURE
 * ════════════════════════════════════════════════════════════ */

typedef struct {
    uint16_t chargeVoltageLimit;        /**< FB voltage regulation limit [mV] */
    uint16_t chargeCurrentLimit;        /**< Fast charge current limit [mA] */
    uint16_t inputCurrentDPMLimit;      /**< Input current DPM limit [mA] */
    uint16_t inputVoltageDPMLimit;      /**< Input voltage DPM limit [mV] */
    uint16_t prechargeCurrentLimit;     /**< Precharge current limit [mA] */
    uint16_t terminationCurrentLimit;   /**< Termination current threshold [mA] */
    bool     terminationControlEnabled; /**< Enable termination current control */
    uint8_t  fastChargeThreshold;       /**< 2-bit VBAT_LOWV threshold (0-3) */
    bool     prechargeControlEnabled;   /**< Enable precharge current control */
    uint8_t  topOffTimer;               /**< 2-bit top-off timer (00=off … 11=45min) */
    uint8_t  watchdogTimer;             /**< 2-bit watchdog timer (00=off … 11=160s) */
    bool     safetyTimerEnabled;        /**< Enable charge safety timer */
    uint8_t  safetyTimer;               /**< 2-bit safety timer (00=5h … 11=24h) */
    bool     safetyTimerSpeed;          /**< Slow timer 2x during DPM */
    uint8_t  constantVoltageTimer;      /**< 4-bit CV timer (0=off, 1-15 hours) */
    uint8_t  autoRechargeThreshold;     /**< 2-bit auto-recharge threshold */
    bool     watchdogTimerResetEnabled; /**< Enable watchdog timer reset */
    bool     CEPinEnabled;              /**< Enable /CE pin function */
    bool     ChargeBehaviorWatchdogExpired; /**< Charge behavior on WD expiry */
    bool     highZModeEnabled;          /**< Enable high-Z mode */
    bool     batteryLoadEnabled;        /**< Enable battery discharge load */
    bool     chargeEnabled;             /**< Enable charging */
    bool     enableMPPT;                /**< Enable MPPT control */
    bool     verbose;                   /**< Enable verbose debug output */
} BQ25756E_Config;

/* ════════════════════════════════════════════════════════════
 *  DRIVER HANDLE  (replaces the C++ class)
 * ════════════════════════════════════════════════════════════ */

typedef struct {
    /* Hardware-dependent settings */
    uint8_t  address;             /**< 7-bit I2C address */
    uint16_t switching_freq;      /**< Switching frequency [kHz] */
    uint8_t  regulation_voltage;  /**< Regulation voltage [V] */
    uint16_t max_charge_current;  /**< Maximum charge current [mA] */
    uint16_t max_input_current;   /**< Maximum input current [mA] */
    uint16_t min_voltage;         /**< Minimum allowable input voltage [mV] */
    uint16_t max_voltage;         /**< Maximum allowable input voltage [mV] */

    /* Active configuration */
    BQ25756E_Config config;

#ifdef BQ25756E_PLATFORM_ARDUINO
    /* Debug output stream pointer — set via bq25756e_set_debug_stream() */
    void* debug_stream; /**< Opaque pointer; cast to Stream* in the .c shim */
#endif
} BQ25756E_Handle;

/* ════════════════════════════════════════════════════════════
 *  PUBLIC API
 * ════════════════════════════════════════════════════════════ */

/**
 * @brief Initialise a handle with hardware parameters (replaces the C++ constructor).
 * @param h                Pointer to an uninitialised BQ25756E_Handle.
 * @param addr             7-bit I2C address (e.g. 0x6A).
 * @param freq             Switching frequency [kHz].
 * @param max_out_current  Maximum charge (output) current [mA].
 * @param max_in_current   Maximum input current [mA].
 * @param min_volt         Minimum allowable input voltage [mV].
 * @param max_volt         Maximum allowable input voltage [mV].
 */
void bq25756e_init_handle(BQ25756E_Handle* h,
                          uint8_t addr,
                          uint16_t freq,
                          uint16_t max_out_current,
                          uint16_t max_in_current,
                          uint16_t min_volt,
                          uint16_t max_volt);

/**
 * @brief Configure the charger with the given BQ25756E_Config.
 * @param h   Pointer to an initialised BQ25756E_Handle.
 * @param cfg Configuration struct with all charge parameters.
 */
void bq25756e_init(BQ25756E_Handle* h, const BQ25756E_Config* cfg);

/* ── Register Getters ── */
uint16_t bq25756e_get_charge_voltage_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_charge_voltage_limit(BQ25756E_Handle* h);

uint16_t bq25756e_get_charge_current_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_charge_current_limit(BQ25756E_Handle* h);

uint16_t bq25756e_get_input_current_dpm_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_input_current_dpm_limit(BQ25756E_Handle* h);

uint16_t bq25756e_get_input_voltage_dpm_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_input_voltage_dpm_limit(BQ25756E_Handle* h);

uint16_t bq25756e_get_reverse_mode_input_current_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_reverse_mode_input_current_limit(BQ25756E_Handle* h);

uint16_t bq25756e_get_reverse_mode_input_voltage_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_reverse_mode_input_voltage_limit(BQ25756E_Handle* h);

uint16_t bq25756e_get_precharge_current_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_precharge_current_limit(BQ25756E_Handle* h);

uint16_t bq25756e_get_termination_current_limit_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_termination_current_limit(BQ25756E_Handle* h);

uint8_t  bq25756e_get_precharge_termination_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_timer_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_three_stage_charge_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charger_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_pin_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_power_path_reverse_mode_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_mppt_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_ts_charging_threshold_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_ts_charging_region_behavior_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_ts_reverse_mode_threshold_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_reverse_undervoltage_control(BQ25756E_Handle* h);

uint16_t bq25756e_get_vac_max_power_point_detected_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_vac_max_power_point_detected(BQ25756E_Handle* h);

/* ── Status Getters ── */
uint8_t  bq25756e_get_charger_status1(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charge_cycle_status(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charger_status2(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charger_status3(BQ25756E_Handle* h);
uint8_t  bq25756e_get_fault_status(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charger_flag1(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charger_flag2(BQ25756E_Handle* h);
uint8_t  bq25756e_get_fault_flag(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charger_mask1(BQ25756E_Handle* h);
uint8_t  bq25756e_get_charger_mask2(BQ25756E_Handle* h);
uint8_t  bq25756e_get_fault_mask(BQ25756E_Handle* h);
uint8_t  bq25756e_get_adc_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_adc_channel_control(BQ25756E_Handle* h);

/* ── ADC Getters ── */
uint16_t bq25756e_get_iac_adc_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_iac_adc(BQ25756E_Handle* h);

uint16_t bq25756e_get_ibat_adc_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_ibat_adc(BQ25756E_Handle* h);

uint16_t bq25756e_get_vac_adc_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_vac_adc(BQ25756E_Handle* h);

uint16_t bq25756e_get_vbat_adc_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_vbat_adc(BQ25756E_Handle* h);

uint16_t bq25756e_get_ts_adc_reg(BQ25756E_Handle* h);
double   bq25756e_get_ts_adc(BQ25756E_Handle* h);

uint16_t bq25756e_get_vfb_adc_reg(BQ25756E_Handle* h);
uint16_t bq25756e_get_vfb_adc(BQ25756E_Handle* h);

uint8_t  bq25756e_get_gate_driver_strength_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_gate_driver_dead_time_control(BQ25756E_Handle* h);
uint8_t  bq25756e_get_part_information(BQ25756E_Handle* h);
uint8_t  bq25756e_get_reverse_mode_battery_discharge_current(BQ25756E_Handle* h);

/* ── Control Functions ── */

void bq25756e_configure_mppt(BQ25756E_Handle* h, bool enable, bool force_sweep, uint8_t sweep_timer);

void bq25756e_set_charge_voltage_limit(BQ25756E_Handle* h, uint16_t voltage_mV);
void bq25756e_set_charge_current_limit(BQ25756E_Handle* h, uint16_t current_mA);
void bq25756e_set_input_current_limit(BQ25756E_Handle* h, uint16_t current_mA);
void bq25756e_set_input_voltage_dpm(BQ25756E_Handle* h, uint16_t voltage_mV);
void bq25756e_set_precharge_current_limit(BQ25756E_Handle* h, uint16_t current_mA);
void bq25756e_set_termination_current_limit(BQ25756E_Handle* h, uint16_t current_mA);

void bq25756e_configure_precharge_termination(BQ25756E_Handle* h,
                                               bool enable_termination,
                                               uint8_t threshold_fast_charge,
                                               bool enable_precharge);

void bq25756e_configure_top_off_timer(BQ25756E_Handle* h, uint8_t top_off_timer);
void bq25756e_configure_watchdog_timer(BQ25756E_Handle* h, uint8_t watchdog_timer);
void bq25756e_configure_charge_safety_timer(BQ25756E_Handle* h,
                                             bool enable_safety_timer,
                                             uint8_t safety_timer,
                                             bool speed_during_dpm);
void bq25756e_configure_constant_voltage_timer(BQ25756E_Handle* h, uint8_t cv_timer);
void bq25756e_set_auto_recharge_threshold(BQ25756E_Handle* h, uint8_t threshold);
void bq25756e_configure_watchdog_timer_reset(BQ25756E_Handle* h, bool enable);
void bq25756e_set_ce_pin(BQ25756E_Handle* h, bool enable);
void bq25756e_configure_charge_behavior_watchdog_expires(BQ25756E_Handle* h, bool disable_charge);
void bq25756e_set_high_z_mode(BQ25756E_Handle* h, bool enable);
void bq25756e_enable_controlled_discharge(BQ25756E_Handle* h, bool enable);
void bq25756e_enable_charge(BQ25756E_Handle* h);
void bq25756e_disable_charge(BQ25756E_Handle* h);
void bq25756e_enable_pins(BQ25756E_Handle* h,
                           bool enable_ichg,
                           bool enable_ilim_hiz,
                           bool enable_pg,
                           bool enable_stat,
						   bool force_ce_pin,
						   bool force_pg_pin,
						   bool force_stat1_pin,
						   bool force_stat2_pin
						   );
void bq25756e_reset_registers(BQ25756E_Handle* h);
void bq25756e_configure_vac_load(BQ25756E_Handle* h, bool enable);
void bq25756e_set_pfm_mode(BQ25756E_Handle* h, bool enable);
void bq25756e_set_reverse_mode(BQ25756E_Handle* h, bool enable);
void bq25756e_set_ts_pin_function(BQ25756E_Handle* h, bool enable);
void bq25756e_configure_adc(BQ25756E_Handle* h,
                             bool enable_adc,
                             bool one_shot,
                             uint8_t sample_speed,
                             bool running_avg,
                             bool init_avg);
void bq25756e_configure_adc_channel(BQ25756E_Handle* h,
                                     bool enable_iac,
                                     bool enable_ibat,
                                     bool enable_vac,
                                     bool enable_vbat,
                                     bool enable_ts,
                                     bool enable_vfb);

/**
 * @brief Configure gate driver strength for all four switches.
 *
 * Each parameter is a 2-bit strength value (0–3), where higher = stronger
 * (faster switching, more EMI). Consult the datasheet for your switching
 * frequency and layout before increasing beyond the default.
 *
 * @param h              Pointer to the handle.
 * @param boost_hs_drv   Boost converter high-side drive strength (0–3).
 * @param buck_hs_drv    Buck converter high-side drive strength  (0–3).
 * @param boost_ls_drv   Boost converter low-side drive strength  (0–3).
 * @param buck_ls_drv    Buck converter low-side drive strength   (0–3).
 */
void bq25756e_configure_gate_driver_strength(BQ25756E_Handle* h,
                                              uint8_t boost_hs_drv,
                                              uint8_t buck_hs_drv,
                                              uint8_t boost_ls_drv,
                                              uint8_t buck_ls_drv);

/**
 * @brief Configure gate driver dead times for both converters.
 *
 * Dead time prevents shoot-through between high-side and low-side FETs.
 * Each parameter is a 2-bit value (0–3). Increasing dead time reduces
 * shoot-through risk but lowers efficiency at high switching frequencies.
 *
 * @param h               Pointer to the handle.
 * @param boost_dead_time Boost converter dead time (0–3).
 * @param buck_dead_time  Buck converter dead time  (0–3).
 */
void bq25756e_configure_gate_driver_dead_time(BQ25756E_Handle* h,
                                               uint8_t boost_dead_time,
                                               uint8_t buck_dead_time);


/* ── Debug / Diagnostics ── */
void bq25756e_print_charger_config(BQ25756E_Handle* h, bool initial_config);
void bq25756e_print_byte_as_binary(BQ25756E_Handle* h, uint8_t value);
void bq25756e_print_2bytes_as_binary(BQ25756E_Handle* h, uint16_t value);

#ifdef BQ25756E_PLATFORM_ARDUINO
/**
 * @brief Set the debug output stream (Arduino only).
 * @param h         Pointer to the handle.
 * @param stream    Pointer to a Stream object (e.g. &Serial), passed as void*.
 */
void bq25756e_set_debug_stream(BQ25756E_Handle* h, void* stream);
#endif

#ifdef __cplusplus
}
#endif

#endif /* BQ25756E_H */
