/* nrf24_conncheck.h — minimal nRF24 connection test (sends 0..10 once/sec) */
#ifndef NRF24_CONNCHECK_H
#define NRF24_CONNCHECK_H

void nrf_check_init(void);   /* call once after MX_SPI1_Init(); blocks until radio responds */
void nrf_check_poll(void);   /* call in while(1); self-paces to 1 Hz */

#endif
