/* nrf24_conncheck.h — nRF24 telemetry transmitter (real sensor values) */
#ifndef NRF24_CONNCHECK_H
#define NRF24_CONNCHECK_H

#include <stdint.h>

/* Packet layout — 16 bytes, little-endian uint16_t × 8.
 * Both sides are LE + packed, so receiver can memcpy straight into this struct.
 *   [0..1]   iac_mA      — AC input current (mA)
 *   [2..3]   ibat_mA     — battery current  (mA)
 *   [4..5]   vac_mV      — AC input voltage (mV)
 *   [6..7]   vbat_mV     — battery voltage  (mV)
 *   [8..9]   temp_cdeg   — MLX temp × 10 °C (int16_t); 0xFFFF = error
 *   [10..11] pressH_mbar — H2 pressure sensor, raw ADC mV (calibrate per sensor)
 *   [12..13] fan1_pwm    — fan 1 duty cycle (%)
 *   [14..15] Tmotor_cdeg — motor temp sensor, raw ADC mV (calibrate per sensor)
 * Max nRF24 DPL payload = 32 bytes → headroom for 8 more uint16_t fields.
 */
#pragma pack(push, 1)
typedef struct {
    uint16_t iac_mA;
    uint16_t ibat_mA;
    uint16_t vac_mV;
    uint16_t vbat_mV;
    uint16_t iset_mA;
    uint8_t  temp_cdeg;
    uint16_t pressH_mbar;
    uint16_t fan1_pwm;
    uint8_t  Tmotor_cdeg;
    uint16_t reset_cause;   /* RCC reset-cause bitmask, see RSTF_* in main.c */
} TelemetryPacket_t;
#pragma pack(pop)

/* Try up to 3 times to initialise the radio.
 * Returns 1 if the chip was found, 0 if absent — never blocks forever. */
uint8_t nrf_telem_init(void);

/* Call in while(1). Self-paces to 1 Hz. No-ops silently if radio is absent. */
void nrf_telem_poll(const TelemetryPacket_t *pkt);

#endif
