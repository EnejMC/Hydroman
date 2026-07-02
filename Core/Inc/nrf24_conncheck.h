/* nrf24_conncheck.h — nRF24 telemetry TX + control RX (via ACK payload) */
#ifndef NRF24_CONNCHECK_H
#define NRF24_CONNCHECK_H

#include <stdint.h>

/* Telemetry packet — little-endian, packed. Receiver memcpy's straight in.
 * Sensor fields plus, at the end, the currently-applied control setpoints so
 * the PC can confirm a command took effect (see ControlPacket_t below). */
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
    uint16_t reset_cause;      /* RCC reset-cause bitmask, see RSTF_* in main.c */
    uint16_t max_iset_mA;      /* applied: input-current ceiling               */
    uint16_t purge_period_ms;  /* applied: time between purges                  */
    uint16_t purge_time_ms;    /* applied: valve-open duration                  */
    uint8_t  arc_cnt;          /* retries for the PREVIOUS packet's TX (0-15); link-quality proxy, no RSSI on this chip */
} TelemetryPacket_t;           /* 25 bytes */
#pragma pack(pop)

/* Control packet — PC → STM32, carried in the nRF24 ACK payload.
 * Only the fields whose CTRL_MASK_* bit is set in `mask` are applied; the
 * STM32 clamps every value to its safe range regardless of what is sent. */
#define CTRL_MAGIC        0xC5
#define CTRL_MASK_ISET    0x01
#define CTRL_MASK_PPERIOD 0x02
#define CTRL_MASK_PTIME   0x04

#pragma pack(push, 1)
typedef struct {
    uint8_t  magic;            /* must equal CTRL_MAGIC or the packet is ignored */
    uint8_t  mask;             /* CTRL_MASK_* bitwise-OR of the valid fields      */
    uint16_t max_iset_mA;
    uint16_t purge_period_ms;
    uint16_t purge_time_ms;
} ControlPacket_t;             /* 8 bytes */
#pragma pack(pop)

/* Try up to 3 times to initialise the radio.
 * Returns 1 if the chip was found, 0 if absent — never blocks forever. */
uint8_t nrf_telem_init(void);

/* Call in while(1). Self-paces to 1 Hz. No-ops silently if radio is absent.
 * If a valid control packet arrived in the ACK payload, it is copied into
 * *ctrl_out (may be NULL to ignore) and the function returns 1. */
uint8_t nrf_telem_poll(const TelemetryPacket_t *pkt, ControlPacket_t *ctrl_out);

/* Auto-retransmit count (0-15) from the last completed TX. Read this and
 * store it into the NEXT packet's arc_cnt field (see main.c) — the nRF24L01+
 * has no RSSI, so this is the best available link-quality signal. */
uint8_t nrf_get_arc_cnt(void);

#endif
