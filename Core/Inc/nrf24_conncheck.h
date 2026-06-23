/* nrf24_conncheck.h — nRF24 telemetry transmitter (real sensor values) */
#ifndef NRF24_CONNCHECK_H
#define NRF24_CONNCHECK_H

#include <stdint.h>

/*
 * Packet layout — 10 bytes, little-endian uint16_t each:
 *   [0..1]  iac_mA    — AC input current (mA)
 *   [2..3]  ibat_mA   — battery current  (mA)
 *   [4..5]  vac_mV    — AC input voltage (mV)
 *   [6..7]  vbat_mV   — battery voltage  (mV)
 *   [8..9]  temp_cdeg — temperature in 0.1 °C units; interpret as int16_t on receiver
 */
typedef struct {
    uint16_t iac_mA;
    uint16_t ibat_mA;
    uint16_t vac_mV;
    uint16_t vbat_mV;
    uint16_t temp_cdeg;  /* (int16_t cast) temp * 10 */
} TelemetryPacket_t;

/* Try up to 3 times to initialise the radio.
 * Returns 1 if the chip was found, 0 if absent — never blocks forever. */
uint8_t nrf_telem_init(void);

/* Call in while(1). Self-paces to 1 Hz. No-ops silently if radio is absent. */
void nrf_telem_poll(const TelemetryPacket_t *pkt);

#endif
