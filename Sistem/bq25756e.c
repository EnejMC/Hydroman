/**
 * @file bq25756e.c
 * @brief BQ25756E battery charge controller driver implementation (pure C).
 *
 * @copyright Copyright (c) 2026 Theo Heng
 * @license MIT License. See LICENSE file for details.
 */

#include <string.h>
#include <stdio.h>
#include "bq25756e.h"

/* ════════════════════════════════════════════════════════════
 *  Arduino Stream shim – forward declaration
 *  The actual body lives in bq25756e_stream_shim.cpp so that
 *  C++ Stream::print() can be called from this pure-C file.
 * ════════════════════════════════════════════════════════════ */
#ifdef BQ25756E_PLATFORM_ARDUINO
extern void bq25756e_stream_print(void* stream, const char* msg);
#endif

/* ════════════════════════════════════════════════════════════
 *  Internal helper – platform-agnostic print
 * ════════════════════════════════════════════════════════════ */
static void charg_print(BQ25756E_Handle* h, const char* msg) {
#ifdef BQ25756E_PLATFORM_ARDUINO
    if (h->debug_stream) {
        bq25756e_stream_print(h->debug_stream, msg);
    }
#elif defined(BQ25756E_PLATFORM_STM32)
    (void)h;
    printf("%s", msg);
#else
    (void)h;
    (void)msg;
#endif
}

/* ════════════════════════════════════════════════════════════
 *  Handle initialisation  (replaces the C++ constructor)
 * ════════════════════════════════════════════════════════════ */
void bq25756e_init_handle(BQ25756E_Handle* h,
                          uint8_t  addr,
                          uint16_t freq,
                          uint16_t max_out_current,
                          uint16_t max_in_current,
                          uint16_t min_volt,
                          uint16_t max_volt)
{
    memset(h, 0, sizeof(*h));
    h->address            = addr;
    h->switching_freq     = freq;
    h->max_charge_current = max_out_current;
    h->max_input_current  = max_in_current;
    h->min_voltage        = min_volt;
    h->max_voltage        = max_volt;
}

/* ════════════════════════════════════════════════════════════
 *  Init – apply full configuration
 * ════════════════════════════════════════════════════════════ */
void bq25756e_init(BQ25756E_Handle* h, const BQ25756E_Config* cfg) {
    h->config = *cfg;

    bq25756e_set_charge_voltage_limit(h, cfg->chargeVoltageLimit);
    bq25756e_set_charge_current_limit(h, cfg->chargeCurrentLimit);
    bq25756e_set_input_current_limit(h, cfg->inputCurrentDPMLimit);
    bq25756e_set_input_voltage_dpm(h, cfg->inputVoltageDPMLimit);
    bq25756e_set_precharge_current_limit(h, cfg->prechargeCurrentLimit);
    bq25756e_set_termination_current_limit(h, cfg->terminationCurrentLimit);
    bq25756e_configure_precharge_termination(h,
                                              cfg->terminationControlEnabled,
                                              cfg->fastChargeThreshold,
                                              cfg->prechargeControlEnabled);
    bq25756e_configure_top_off_timer(h, cfg->topOffTimer);
    bq25756e_configure_watchdog_timer(h, cfg->watchdogTimer);
    bq25756e_configure_charge_safety_timer(h,
                                           cfg->safetyTimerEnabled,
                                           cfg->safetyTimer,
                                           cfg->safetyTimerSpeed);
    bq25756e_configure_constant_voltage_timer(h, cfg->constantVoltageTimer);
    bq25756e_set_auto_recharge_threshold(h, cfg->autoRechargeThreshold);
    bq25756e_configure_watchdog_timer_reset(h, false);
    bq25756e_set_ce_pin(h, cfg->CEPinEnabled);
    bq25756e_configure_charge_behavior_watchdog_expires(h, cfg->ChargeBehaviorWatchdogExpired);
    bq25756e_set_high_z_mode(h, cfg->highZModeEnabled);
    bq25756e_enable_controlled_discharge(h, cfg->batteryLoadEnabled);
    if (cfg->chargeEnabled) { bq25756e_enable_charge(h); } else { bq25756e_disable_charge(h); }
    bq25756e_enable_pins(h, true, true, true, true, false, false, false, false);
    bq25756e_configure_vac_load(h, true);
    bq25756e_set_pfm_mode(h, false);
    bq25756e_set_ts_pin_function(h, false);
    bq25756e_configure_mppt(h, cfg->enableMPPT, false, 0x00);
    bq25756e_configure_adc(h, true, false, 0x00, true, false);

    bq25756e_print_charger_config(h, true);
}

/* ════════════════════════════════════════════════════════════
 *  Register Getters
 * ════════════════════════════════════════════════════════════ */

uint16_t bq25756e_get_charge_voltage_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_CHARGE_VOLTAGE_LIMIT)
           & BQ25756E_CHG_VOLTAGE_LIMIT;
}

uint16_t bq25756e_get_charge_voltage_limit(BQ25756E_Handle* h) {
    /* step = 2 mV, offset = 1504 mV */
    return bq25756e_get_charge_voltage_limit_reg(h) * 2u + 1504u;
}

uint16_t bq25756e_get_charge_current_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_CHARGE_CURRENT_LIMIT)
           & BQ25756E_CHG_CURRENT_LIMIT;
}

uint16_t bq25756e_get_charge_current_limit(BQ25756E_Handle* h) {
    return (bq25756e_get_charge_current_limit_reg(h) >> 2) * 50u;
}

uint16_t bq25756e_get_input_current_dpm_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_INPUT_CURRENT_DPM_LIMIT)
           & BQ25756E_INPUT_CURRENT_DPM_LIMIT;
}

uint16_t bq25756e_get_input_current_dpm_limit(BQ25756E_Handle* h) {
    return (bq25756e_get_input_current_dpm_limit_reg(h) >> 2) * 50u;
}

uint16_t bq25756e_get_input_voltage_dpm_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_INPUT_VOLTAGE_DPM_LIMIT)
           & BQ25756E_INPUT_VOLTAGE_DPM_LIMIT;
}

uint16_t bq25756e_get_input_voltage_dpm_limit(BQ25756E_Handle* h) {
    return (bq25756e_get_input_voltage_dpm_limit_reg(h) >> 2) * 20u;
}

uint16_t bq25756e_get_reverse_mode_input_current_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_REVERSE_MODE_INPUT_CURRENT_LIMIT)
           & BQ25756E_REVERSE_MODE_INPUT_CURRENT_LIMIT;
}

uint16_t bq25756e_get_reverse_mode_input_current_limit(BQ25756E_Handle* h) {
    return (bq25756e_get_reverse_mode_input_current_limit_reg(h) >> 2) * 50u;
}

uint16_t bq25756e_get_reverse_mode_input_voltage_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_REVERSE_MODE_INPUT_VOLTAGE_LIMIT)
           & BQ25756E_REVERSE_MODE_INPUT_VOLTAGE_LIMIT;
}

uint16_t bq25756e_get_reverse_mode_input_voltage_limit(BQ25756E_Handle* h) {
    return (bq25756e_get_reverse_mode_input_voltage_limit_reg(h) >> 2) * 20u;
}

uint16_t bq25756e_get_precharge_current_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_PRECHARGE_CURRENT_LIMIT)
           & BQ25756E_PRECHARGE_CURRENT_LIMIT;
}

uint16_t bq25756e_get_precharge_current_limit(BQ25756E_Handle* h) {
    return (bq25756e_get_precharge_current_limit_reg(h) >> 2) * 50u;
}

uint16_t bq25756e_get_termination_current_limit_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_TERMINATION_CURRENT_LIMIT)
           & BQ25756E_TERMINATION_CURRENT_LIMIT;
}

uint16_t bq25756e_get_termination_current_limit(BQ25756E_Handle* h) {
    return (bq25756e_get_termination_current_limit_reg(h) >> 2) * 50u;
}

uint8_t bq25756e_get_precharge_termination_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_PRECHARGE_TERMINATION_CONTROL)
           & BQ25756E_PRECHARGE_TERMINATION_CONTROL;
}

uint8_t bq25756e_get_timer_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_TIMER_CONTROL);
}

uint8_t bq25756e_get_three_stage_charge_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_THREE_STAGE_CHARGE_CONTROL);
}

uint8_t bq25756e_get_charger_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_CONTROL);
}

uint8_t bq25756e_get_pin_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_PIN_CONTROL);
}

uint8_t bq25756e_get_power_path_reverse_mode_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_POWER_PATH_REVERSE_MODE_CONTROL)
           & BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL;
}

uint8_t bq25756e_get_mppt_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_MPPT_CONTROL)
           & BQ25756E_MPPT_CONTROL;
}

uint8_t bq25756e_get_ts_charging_threshold_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_TS_CHARGING_THRESHOLD_CONTROL);
}

uint8_t bq25756e_get_ts_charging_region_behavior_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_TS_CHARGING_REGION_BEHAVIOR_CONTROL)
           & BQ25756E_TS_CHARGING_REGION_BEHAVIOR;
}

uint8_t bq25756e_get_ts_reverse_mode_threshold_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_TS_REVERSE_MODE_THRESHOLD_CONTROL)
           & BQ25756E_TS_REVERSE_MODE_THRESHOLD_CONTROL;
}

uint8_t bq25756e_get_reverse_undervoltage_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_REVERSE_UNDERVOLTAGE_CONTROL)
           & BQ25756E_REVERSE_UNDERVOLTAGE_SYSREV_UV;
}

uint16_t bq25756e_get_vac_max_power_point_detected_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_VAC_MAX_POWER_POINT_DETECTED)
           & BQ25756E_VAC_MAX_POWER_POINT_DETECTED_MASK;
}

uint16_t bq25756e_get_vac_max_power_point_detected(BQ25756E_Handle* h) {
    return (bq25756e_get_vac_max_power_point_detected_reg(h) >> 2) * 20u;
}

/* ── Status Getters ── */

uint8_t bq25756e_get_charger_status1(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_STATUS_1);
}

uint8_t bq25756e_get_charge_cycle_status(BQ25756E_Handle* h) {
    return bq25756e_get_charger_status1(h) & BQ25756E_CHG_STATUS_1_CHARGE_STAT_2;
}

uint8_t bq25756e_get_charger_status2(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_STATUS_2);
}

uint8_t bq25756e_get_charger_status3(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_STATUS_3);
}

uint8_t bq25756e_get_fault_status(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_FAULT_STATUS);
}

uint8_t bq25756e_get_charger_flag1(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_FLAG_1);
}

uint8_t bq25756e_get_charger_flag2(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_FLAG_2);
}

uint8_t bq25756e_get_fault_flag(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_FAULT_FLAG);
}

uint8_t bq25756e_get_charger_mask1(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_MASK_1);
}

uint8_t bq25756e_get_charger_mask2(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_CHARGER_MASK_2);
}

uint8_t bq25756e_get_fault_mask(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_FAULT_MASK);
}

uint8_t bq25756e_get_adc_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_ADC_CONTROL);
}

uint8_t bq25756e_get_adc_channel_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_ADC_CHANNEL_CONTROL);
}

/* ── ADC Getters ── */

uint16_t bq25756e_get_iac_adc_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_IAC_ADC);
}

uint16_t bq25756e_get_iac_adc(BQ25756E_Handle* h) {
    /* Step: 0.8 mA; keep as integer — truncates sub-mA part */
    return (uint16_t)(bq25756e_get_iac_adc_reg(h) * 0.8);
}

uint16_t bq25756e_get_ibat_adc_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_IBAT_ADC);
}

uint16_t bq25756e_get_ibat_adc(BQ25756E_Handle* h) {
    return bq25756e_get_ibat_adc_reg(h) * 2u;
}

uint16_t bq25756e_get_vac_adc_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_VAC_ADC);
}

uint16_t bq25756e_get_vac_adc(BQ25756E_Handle* h) {
    return bq25756e_get_vac_adc_reg(h) * 2u;
}

uint16_t bq25756e_get_vbat_adc_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_VBAT_ADC);
}

uint16_t bq25756e_get_vbat_adc(BQ25756E_Handle* h) {
    return bq25756e_get_vbat_adc_reg(h) * 2u;
}

uint16_t bq25756e_get_ts_adc_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_TS_ADC);
}

double bq25756e_get_ts_adc(BQ25756E_Handle* h) {
    return bq25756e_get_ts_adc_reg(h) * 0.09765625;
}

uint16_t bq25756e_get_vfb_adc_reg(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register16(h->address, BQ25756E_REG_VFB_ADC);
}

uint16_t bq25756e_get_vfb_adc(BQ25756E_Handle* h) {
    return bq25756e_get_vfb_adc_reg(h);
}

uint8_t bq25756e_get_gate_driver_strength_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_GATE_DRIVER_STRENGTH_CONTROL);
}

uint8_t bq25756e_get_gate_driver_dead_time_control(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_GATE_DRIVER_DEAD_TIME_CONTROL)
           & BQ25756E_BOOST_DEAD_TIME_CONTROL;
}

uint8_t bq25756e_get_part_information(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_PART_INFORMATION)
           & BQ25756E_PART_INFO;
}

uint8_t bq25756e_get_reverse_mode_battery_discharge_current(BQ25756E_Handle* h) {
    return bq25756e_i2c_read_register(h->address, BQ25756E_REG_REVERSE_MODE_BATTERY_DISCHARGE_CURRENT)
           & BQ25756E_IBAT_REV_CONTROL;
}

/* ════════════════════════════════════════════════════════════
 *  Control Functions
 * ════════════════════════════════════════════════════════════ */

/**
 * @brief Configure the MPPT control register.
 * @param h            Pointer to the handle.
 * @param enable       true to enable MPPT.
 * @param force_sweep  true to force a full panel sweep immediately.
 * @param sweep_timer  2-bit periodic sweep timer (0=disabled, 1=30s, 2=60s, 3=90s).
 */
void bq25756e_configure_mppt(BQ25756E_Handle* h,
                              bool enable,
                              bool force_sweep,
                              uint8_t sweep_timer)
{
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_MPPT_CONTROL,
                                  BQ25756E_MPPT_CONTROL_EN_MPPT,
                                  enable);
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_MPPT_CONTROL,
                                  BQ25756E_MPPT_CONTROL_FORCE_SWEEP,
                                  force_sweep);
    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_MPPT_CONTROL,
                                       BQ25756E_MPPT_CONTROL_FULL_SWEEP_TMR_MASK,
                                       (uint8_t)(sweep_timer << 1));
}


void bq25756e_set_charge_voltage_limit(BQ25756E_Handle* h, uint16_t voltage_mV) {
    const uint16_t minV = 1504u;
    const uint16_t maxV = 1566u;
    char buf[80];

    if (voltage_mV < minV || voltage_mV > maxV) {
        snprintf(buf, sizeof(buf),
                 "Error: Voltage out of range (%umV - %umV)\n", minV, maxV);
        charg_print(h, buf);
        voltage_mV = 1536u;
    }
    uint8_t reg_value = (uint8_t)((voltage_mV - minV) / 2u) & (uint8_t)BQ25756E_CHG_VOLTAGE_LIMIT;
    bq25756e_i2c_write_register(h->address, BQ25756E_REG_CHARGE_VOLTAGE_LIMIT, reg_value);
}

void bq25756e_set_charge_current_limit(BQ25756E_Handle* h, uint16_t current_mA) {
    const uint16_t minC = 400u;
    uint16_t effectiveMax = (h->max_charge_current < 20000u) ? h->max_charge_current : 20000u;
    char buf[80];

    if (current_mA < minC || current_mA > effectiveMax) {
        snprintf(buf, sizeof(buf),
                 "Error: Charge current out of range (%umA - %umA)\n", minC, effectiveMax);
        charg_print(h, buf);
        current_mA = minC;
    }
    h->config.chargeCurrentLimit = current_mA;
    uint16_t reg_value = (uint16_t)((current_mA / 50u) << 2);
    uint16_t cur = bq25756e_i2c_read_register16(h->address, BQ25756E_REG_CHARGE_CURRENT_LIMIT);
    cur &= (uint16_t)(~BQ25756E_CHG_CURRENT_LIMIT);
    cur |= reg_value;
    bq25756e_i2c_write_register16(h->address, BQ25756E_REG_CHARGE_CURRENT_LIMIT, cur);
}

void bq25756e_set_input_current_limit(BQ25756E_Handle* h, uint16_t current_mA) {
    const uint16_t minC = 400u;
    uint16_t effectiveMax = (h->max_input_current < 20000u) ? h->max_input_current : 20000u;
    char buf[80];

    if (current_mA < minC || current_mA > effectiveMax) {
        snprintf(buf, sizeof(buf),
                 "Error: Input current out of range (%umA - %umA)\n", minC, effectiveMax);
        charg_print(h, buf);
        return;
    }
    uint16_t reg_value = (uint16_t)((current_mA / 50u) << 2);
    uint16_t cur = bq25756e_i2c_read_register16(h->address, BQ25756E_REG_INPUT_CURRENT_DPM_LIMIT);
    cur &= (uint16_t)(~BQ25756E_INPUT_CURRENT_DPM_LIMIT);
    cur |= reg_value;
    bq25756e_i2c_write_register16(h->address, BQ25756E_REG_INPUT_CURRENT_DPM_LIMIT, cur);
}

void bq25756e_set_input_voltage_dpm(BQ25756E_Handle* h, uint16_t voltage_mV) {
    char buf[96];

    if (voltage_mV < h->min_voltage || voltage_mV > h->max_voltage) {
        snprintf(buf, sizeof(buf),
                 "Error: Input Voltage DPM out of range (%umV - %umV)\n",
                 h->min_voltage, h->max_voltage);
        charg_print(h, buf);
        voltage_mV = h->min_voltage;
    }
    uint16_t reg_value = (uint16_t)((voltage_mV / 20u) << 2);
    uint16_t cur = bq25756e_i2c_read_register16(h->address, BQ25756E_REG_INPUT_VOLTAGE_DPM_LIMIT);
    cur &= (uint16_t)(~BQ25756E_INPUT_VOLTAGE_DPM_LIMIT);
    cur |= reg_value;
    bq25756e_i2c_write_register16(h->address, BQ25756E_REG_INPUT_VOLTAGE_DPM_LIMIT, cur);
}

void bq25756e_set_precharge_current_limit(BQ25756E_Handle* h, uint16_t current_mA) {
    if (current_mA < 250u || current_mA > 10000u) {
        charg_print(h, "Error: Precharge current out of range (250mA - 10000mA)\n");
        current_mA = 250u;
    }
    h->config.prechargeCurrentLimit = current_mA;
    uint16_t reg_value = (uint16_t)((current_mA / 50u) << 2);
    uint16_t cur = bq25756e_i2c_read_register16(h->address, BQ25756E_REG_PRECHARGE_CURRENT_LIMIT);
    cur &= (uint16_t)(~BQ25756E_PRECHARGE_CURRENT_LIMIT);
    cur |= reg_value;
    bq25756e_i2c_write_register16(h->address, BQ25756E_REG_PRECHARGE_CURRENT_LIMIT, cur);
}

void bq25756e_set_termination_current_limit(BQ25756E_Handle* h, uint16_t current_mA) {
    if (current_mA < 250u || current_mA > 10000u) {
        charg_print(h, "Error: Termination current out of range (250mA - 10000mA)\n");
        current_mA = 250u;
    }
    h->config.terminationCurrentLimit = current_mA;
    uint16_t reg_value = (uint16_t)((current_mA / 50u) << 2);
    uint16_t cur = bq25756e_i2c_read_register16(h->address, BQ25756E_REG_TERMINATION_CURRENT_LIMIT);
    cur &= (uint16_t)(~BQ25756E_TERMINATION_CURRENT_LIMIT);
    cur |= reg_value;
    bq25756e_i2c_write_register16(h->address, BQ25756E_REG_TERMINATION_CURRENT_LIMIT, cur);
}

void bq25756e_configure_precharge_termination(BQ25756E_Handle* h,
                                               bool enable_termination,
                                               uint8_t threshold_fast_charge,
                                               bool enable_precharge)
{
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_PRECHARGE_TERMINATION_CONTROL,
                                  BQ25756E_EN_TERM,
                                  enable_termination);
    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_PRECHARGE_TERMINATION_CONTROL,
                                       BQ25756E_VBAT_LOWV,
                                       (uint8_t)(threshold_fast_charge << 1));
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_PRECHARGE_TERMINATION_CONTROL,
                                  BQ25756E_EN_PRECHG,
                                  enable_precharge);
}

void bq25756e_configure_top_off_timer(BQ25756E_Handle* h, uint8_t top_off_timer) {
    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_TIMER_CONTROL,
                                       BQ25756E_TIMER_CONTROL_TOPOFF_TMR,
                                       (uint8_t)(top_off_timer << 6));
}

void bq25756e_configure_watchdog_timer(BQ25756E_Handle* h, uint8_t watchdog_timer) {
    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_TIMER_CONTROL,
                                       BQ25756E_TIMER_CONTROL_WATCHDOG,
                                       (uint8_t)(watchdog_timer << 4));
}

void bq25756e_configure_charge_safety_timer(BQ25756E_Handle* h,
                                             bool enable_safety_timer,
                                             uint8_t safety_timer,
                                             bool speed_during_dpm)
{
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_TIMER_CONTROL,
                                  BQ25756E_TIMER_CONTROL_EN_CHG_TMR,
                                  enable_safety_timer);
    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_TIMER_CONTROL,
                                       BQ25756E_TIMER_CONTROL_CHG_TMR,
                                       (uint8_t)(safety_timer << 1));
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_TIMER_CONTROL,
                                  BQ25756E_TIMER_CONTROL_EN_TMR2X,
                                  speed_during_dpm);
}

void bq25756e_configure_constant_voltage_timer(BQ25756E_Handle* h, uint8_t cv_timer) {
    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_THREE_STAGE_CHARGE_CONTROL,
                                       BQ25756E_THREE_STAGE_CHARGE_CONTROL_CV_TMR,
                                       cv_timer);
}

void bq25756e_set_auto_recharge_threshold(BQ25756E_Handle* h, uint8_t threshold) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_VRECHG,
                                  (bool)threshold);
}

void bq25756e_configure_watchdog_timer_reset(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_WD_RST,
                                  enable);
}

void bq25756e_set_ce_pin(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_DIS_CE_PIN,
                                  !enable);
}

void bq25756e_configure_charge_behavior_watchdog_expires(BQ25756E_Handle* h, bool disable_charge) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_EN_CHG_BIT_RST,
                                  !disable_charge);
}

void bq25756e_set_high_z_mode(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_EN_HIZ,
                                  enable);
}

void bq25756e_enable_controlled_discharge(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_EN_IBAT_LOAD,
                                  enable);
}

void bq25756e_enable_charge(BQ25756E_Handle* h) {
    h->config.chargeEnabled = true;
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_EN_CHG,
                                  true);
}

void bq25756e_disable_charge(BQ25756E_Handle* h) {
    h->config.chargeEnabled = false;
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_CHARGER_CONTROL,
                                  BQ25756E_CHARGER_CONTROL_EN_CHG,
                                  false);
}

void bq25756e_enable_pins(BQ25756E_Handle* h,
                           bool enable_ichg,
                           bool enable_ilim_hiz,
                           bool enable_pg,
                           bool enable_stat,
						   bool force_ce_pin,
						   bool force_pg_pin,
						   bool force_stat1_pin,
						   bool force_stat2_pin
						   )
{
    uint8_t pin_ctrl = (uint8_t)(
        ((uint8_t)enable_ichg    << 7) |
        ((uint8_t)enable_ilim_hiz << 6) |
        ((uint8_t)(!enable_pg)   << 5) |
        ((uint8_t)(!enable_stat) << 4)	|
		((uint8_t)force_ce_pin    << 3) |
		((uint8_t)force_pg_pin << 2) |
		((uint8_t)force_stat1_pin  << 1) |
		((uint8_t)force_stat2_pin << 0)
    );
    bq25756e_i2c_write_register(h->address, BQ25756E_REG_PIN_CONTROL, pin_ctrl);
}

void bq25756e_reset_registers(BQ25756E_Handle* h) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_POWER_PATH_REVERSE_MODE_CONTROL,
                                  BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_REG_RST,
                                  true);
}

void bq25756e_configure_vac_load(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_POWER_PATH_REVERSE_MODE_CONTROL,
                                  BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_EN_IAC_LOAD,
                                  enable);
}

void bq25756e_set_pfm_mode(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_POWER_PATH_REVERSE_MODE_CONTROL,
                                  BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_EN_PFM,
                                  enable);
}

void bq25756e_set_reverse_mode(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_POWER_PATH_REVERSE_MODE_CONTROL,
                                  BQ25756E_POWER_PATH_REVERSE_MODE_CONTROL_EN_REV,
                                  enable);
}

void bq25756e_set_ts_pin_function(BQ25756E_Handle* h, bool enable) {
    bq25756e_i2c_modify_register(h->address,
                                  BQ25756E_REG_TS_CHARGING_REGION_BEHAVIOR_CONTROL,
                                  BQ25756E_TS_CHARGING_REGION_BEHAVIOR_EN_TS,
                                  enable);
}

void bq25756e_configure_adc(BQ25756E_Handle* h,
                             bool enable_adc,
                             bool one_shot,
                             uint8_t sample_speed,
                             bool running_avg,
                             bool init_avg)
{
    uint8_t adc_ctrl = (uint8_t)(
        ((uint8_t)enable_adc  << 7) |
        ((uint8_t)one_shot    << 6) |
        ((uint8_t)sample_speed << 4) |
        ((uint8_t)running_avg << 3) |
        ((uint8_t)init_avg    << 2)
    );
    bq25756e_i2c_write_register(h->address, BQ25756E_REG_ADC_CONTROL, adc_ctrl);
}

void bq25756e_configure_adc_channel(BQ25756E_Handle* h,
                                     bool enable_iac,
                                     bool enable_ibat,
                                     bool enable_vac,
                                     bool enable_vbat,
                                     bool enable_ts,
                                     bool enable_vfb)
{
    /* ADC channel bits are active-low: 0 = enabled, 1 = disabled */
    uint8_t ch_ctrl = (uint8_t)(
        ((uint8_t)(!enable_iac)  << 7) |
        ((uint8_t)(!enable_ibat) << 6) |
        ((uint8_t)(!enable_vac)  << 5) |
        ((uint8_t)(!enable_vbat) << 4) |
        ((uint8_t)(!enable_ts)   << 2) |
        ((uint8_t)(!enable_vfb)  << 1)
    );
    bq25756e_i2c_write_register(h->address, BQ25756E_REG_ADC_CHANNEL_CONTROL, ch_ctrl);
}

/**
 * @brief Configure gate driver strength for all four switches.
 * REG_GATE_DRIVER_STRENGTH_CONTROL (0x3B)
 *
 *   Bits 7:6  BOOST_HS_DRV
 *   Bits 5:4  BUCK_HS_DRV
 *   Bits 3:2  BOOST_LS_DRV
 *   Bits 1:0  BUCK_LS_DRV
 */
void bq25756e_configure_gate_driver_strength(BQ25756E_Handle* h,
                                              uint8_t boost_hs_drv,
                                              uint8_t buck_hs_drv,
                                              uint8_t boost_ls_drv,
                                              uint8_t buck_ls_drv)
{
    /* Clamp each field to 2 bits */
    boost_hs_drv &= 0x03u;
    buck_hs_drv  &= 0x03u;
    boost_ls_drv &= 0x03u;
    buck_ls_drv  &= 0x03u;

    uint8_t reg_value = (uint8_t)((boost_hs_drv << 6) |
                                   (buck_hs_drv  << 4) |
                                   (boost_ls_drv << 2) |
                                   (buck_ls_drv  << 0));

    bq25756e_i2c_write_register(h->address,
                                 BQ25756E_REG_GATE_DRIVER_STRENGTH_CONTROL,
                                 reg_value);
}

/**
 * @brief Configure gate driver dead times for both converters.
 * REG_GATE_DRIVER_DEAD_TIME_CONTROL (0x3C)
 *
 *   Bits 3:2  BOOST_DEAD_TIME
 *   Bits 1:0  BUCK_DEAD_TIME
 *
 * Only the lower nibble (bits 3:0) is writable; upper nibble is reserved.
 */
void bq25756e_configure_gate_driver_dead_time(BQ25756E_Handle* h,
                                               uint8_t boost_dead_time,
                                               uint8_t buck_dead_time)
{
    /* Clamp each field to 2 bits */
    boost_dead_time &= 0x03u;
    buck_dead_time  &= 0x03u;

    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_GATE_DRIVER_DEAD_TIME_CONTROL,
                                       BQ25756E_BOOST_DEAD_TIME,
                                       (uint8_t)(boost_dead_time << 2));

    bq25756e_i2c_modify_register_bits(h->address,
                                       BQ25756E_REG_GATE_DRIVER_DEAD_TIME_CONTROL,
                                       BQ25756E_BUCK_DEAD_TIME,
                                       buck_dead_time);
}


/* ════════════════════════════════════════════════════════════
 *  Debug / Diagnostics
 * ════════════════════════════════════════════════════════════ */

#ifdef BQ25756E_PLATFORM_ARDUINO
void bq25756e_set_debug_stream(BQ25756E_Handle* h, void* stream) {
    h->debug_stream = stream;
}
#endif

void bq25756e_print_byte_as_binary(BQ25756E_Handle* h, uint8_t value) {
    char bit[2] = {'0', '\0'};
    int i;
    for (i = 7; i >= 0; i--) {
        bit[0] = ((value >> i) & 1) ? '1' : '0';
        charg_print(h, bit);
    }
    charg_print(h, "  ");
}

void bq25756e_print_2bytes_as_binary(BQ25756E_Handle* h, uint16_t value) {
    char bit[2] = {'0', '\0'};
    int i;
    for (i = 15; i >= 0; i--) {
        bit[0] = ((value >> i) & 1) ? '1' : '0';
        charg_print(h, bit);
    }
    charg_print(h, "  ");
}

void bq25756e_print_charger_config(BQ25756E_Handle* h, bool initial_config) {
    char buf[64];
    (void)initial_config;

    charg_print(h, "----- CHARGER CONFIGURATION REGISTERS -----\n");

    charg_print(h, "Charge Voltage Limit: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_charge_voltage_limit_reg(h));
    snprintf(buf, sizeof(buf), "(%u mV) ", bq25756e_get_charge_voltage_limit(h));
    charg_print(h, buf);

    charg_print(h, "Charge Current Limit: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_charge_current_limit_reg(h));
    snprintf(buf, sizeof(buf), "(%u mA) ", bq25756e_get_charge_current_limit(h));
    charg_print(h, buf);

    charg_print(h, "Input Current DPM Limit: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_input_current_dpm_limit_reg(h));
    snprintf(buf, sizeof(buf), "(%u mA)\n", bq25756e_get_input_current_dpm_limit(h));
    charg_print(h, buf);

    charg_print(h, "Input Voltage DPM Limit: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_input_voltage_dpm_limit_reg(h));
    snprintf(buf, sizeof(buf), "(%u mV) ", bq25756e_get_input_voltage_dpm_limit(h));
    charg_print(h, buf);

    charg_print(h, "Precharge Current Limit: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_precharge_current_limit_reg(h));
    snprintf(buf, sizeof(buf), "(%u mA) ", bq25756e_get_precharge_current_limit(h));
    charg_print(h, buf);

    charg_print(h, "Termination Current Limit: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_termination_current_limit_reg(h));
    snprintf(buf, sizeof(buf), "(%u mA)\n", bq25756e_get_termination_current_limit(h));
    charg_print(h, buf);

    charg_print(h, "Precharge Termination Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_precharge_termination_control(h));
    charg_print(h, "- Timer Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_timer_control(h));
    charg_print(h, "- Three-Stage Charge Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_three_stage_charge_control(h));
    charg_print(h, "- Charger Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_control(h));
    charg_print(h, "- Pin Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_pin_control(h));
    charg_print(h, "\n");

    charg_print(h, "Power Path Reverse Mode Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_power_path_reverse_mode_control(h));
    charg_print(h, "MPPT Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_mppt_control(h));
    charg_print(h, " - TS Charging Threshold Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_ts_charging_threshold_control(h));
    charg_print(h, " - TS Charging Region Behavior Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_ts_charging_region_behavior_control(h));
    charg_print(h, "\n");

    charg_print(h, "TS Reverse Mode Threshold Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_ts_reverse_mode_threshold_control(h));
    charg_print(h, " - Reverse Undervoltage Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_reverse_undervoltage_control(h));
    charg_print(h, "\n");

    charg_print(h, "VAC Max Power Point Detected: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_vac_max_power_point_detected_reg(h));
    snprintf(buf, sizeof(buf), "(%u mV) ", bq25756e_get_vac_max_power_point_detected(h));
    charg_print(h, buf);

    charg_print(h, "Charger Status 1: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_status1(h));
    charg_print(h, "Charger Status 2: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_status2(h));
    charg_print(h, "Charger Status 3: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_status3(h));
    charg_print(h, "Fault Status: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_fault_status(h));
    charg_print(h, "\n");

    charg_print(h, "Charger Flag 1: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_flag1(h));
    charg_print(h, "Charger Flag 2: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_flag2(h));
    charg_print(h, "Fault Flag: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_fault_flag(h));
    charg_print(h, "Charger Mask 1: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_mask1(h));
    charg_print(h, "Charger Mask 2: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_charger_mask2(h));
    charg_print(h, "Fault Mask: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_fault_mask(h));
    charg_print(h, "\n");

    charg_print(h, "ADC Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_adc_control(h));
    charg_print(h, "ADC Channel Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_adc_channel_control(h));

    charg_print(h, "IAC ADC: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_iac_adc_reg(h));
    snprintf(buf, sizeof(buf), "(%u mA) ", bq25756e_get_iac_adc(h));
    charg_print(h, buf);

    charg_print(h, "IBAT ADC: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_ibat_adc_reg(h));
    snprintf(buf, sizeof(buf), "(%u mA) ", bq25756e_get_ibat_adc(h));
    charg_print(h, buf);

    charg_print(h, "VAC ADC: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_vac_adc_reg(h));
    snprintf(buf, sizeof(buf), "(%u mV)\n", bq25756e_get_vac_adc(h));
    charg_print(h, buf);

    charg_print(h, "VBAT ADC: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_vbat_adc_reg(h));
    snprintf(buf, sizeof(buf), "(%u mV) ", bq25756e_get_vbat_adc(h));
    charg_print(h, buf);

    {
        double ts = bq25756e_get_ts_adc(h);
        charg_print(h, "TS ADC: ");
        bq25756e_print_2bytes_as_binary(h, bq25756e_get_ts_adc_reg(h));
        snprintf(buf, sizeof(buf), "(%u.%02u %%) ",
                 (uint16_t)ts, (uint16_t)(ts * 100.0) % 100u);
        charg_print(h, buf);
    }

    charg_print(h, "VFB ADC: ");
    bq25756e_print_2bytes_as_binary(h, bq25756e_get_vfb_adc_reg(h));
    snprintf(buf, sizeof(buf), "(%u mV)\n", bq25756e_get_vfb_adc(h));
    charg_print(h, buf);

    charg_print(h, "Gate Driver Strength Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_gate_driver_strength_control(h));
    charg_print(h, "Gate Driver Dead Time Control: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_gate_driver_dead_time_control(h));
    charg_print(h, "Part Information: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_part_information(h));
    charg_print(h, "Reverse Mode Battery Discharge Current: ");
    bq25756e_print_byte_as_binary(h, bq25756e_get_reverse_mode_battery_discharge_current(h));
    charg_print(h, "\n\n");
}
