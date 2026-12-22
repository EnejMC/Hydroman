/* ============================================================================
 *  nRF24L01+  TELEMETRY  —  STM32G483  (transmitter)
 *  ----------------------------------------------------------------------------
 *  Sends a 10-byte packet of sensor readings once per second.
 *  If the nRF24 is absent at startup, nrf_telem_init() returns 0 after
 *  three attempts and the rest of the code never touches SPI again.
 *
 *  Pins (matches schematic):
 *    SPI1 : PA5 SCK, PA6 MISO, PA7 MOSI  (AF5)
 *    CSN  : PB0  GPIO output, init HIGH
 *    CE   : PB1  GPIO output, init LOW
 *    IRQ  : PB2  input, unused (polled via STATUS register)
 * ========================================================================== */

#include "main.h"
#include "nrf24_conncheck.h"
#include <stdint.h>
#include <string.h>

extern SPI_HandleTypeDef hspi1;
#define NRF_SPI   (&hspi1)

/* ---- control pins ------------------------------------------------------- */
#define CSN_PORT  GPIOB
#define CSN_PIN   GPIO_PIN_0
#define CE_PORT   GPIOB
#define CE_PIN    GPIO_PIN_1

/* ---- shared protocol (must match the Pi receiver) ----------------------- */
#define ADDR_LEN     5
static const uint8_t PIPE_ADDR[ADDR_LEN] = {0x31, 0x4E, 0x6F, 0x64, 0x65};
#define RF_CHANNEL   76

/* ---- nRF24 commands / registers ----------------------------------------- */
#define R_REGISTER     0x00
#define W_REGISTER     0x20
#define R_RX_PAYLOAD   0x61
#define W_TX_PAYLOAD   0xA0
#define R_RX_PL_WID    0x60
#define FLUSH_TX       0xE1
#define FLUSH_RX       0xE2
#define NRF_NOP        0xFF

#define REG_CONFIG     0x00
#define REG_EN_AA      0x01
#define REG_EN_RXADDR  0x02
#define REG_SETUP_AW   0x03
#define REG_SETUP_RETR 0x04
#define REG_RF_CH      0x05
#define REG_RF_SETUP   0x06
#define REG_STATUS     0x07
#define REG_RX_ADDR_P0 0x0A
#define REG_TX_ADDR    0x10
#define REG_DYNPD      0x1C
#define REG_FEATURE    0x1D
#define REG_OBSERVE_TX 0x08

#define STAT_RX_DR   (1u << 6)
#define STAT_TX_DS   (1u << 5)
#define STAT_MAX_RT  (1u << 4)

/* ---- pin helpers -------------------------------------------------------- */
static inline void csn_low (void) { HAL_GPIO_WritePin(CSN_PORT, CSN_PIN, GPIO_PIN_RESET); }
static inline void csn_high(void) { HAL_GPIO_WritePin(CSN_PORT, CSN_PIN, GPIO_PIN_SET);   }
static inline void ce_low  (void) { HAL_GPIO_WritePin(CE_PORT,  CE_PIN,  GPIO_PIN_RESET); }
static inline void ce_high (void) { HAL_GPIO_WritePin(CE_PORT,  CE_PIN,  GPIO_PIN_SET);   }

/* ---- DWT microsecond delay for the CE pulse ----------------------------- */
static void dwt_delay_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
}
static void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t cyc   = us * (SystemCoreClock / 1000000u);
    while ((DWT->CYCCNT - start) < cyc) { }
}

/* ---- SPI primitives ----------------------------------------------------- */
static uint8_t spi_byte(uint8_t tx)
{
    uint8_t rx = 0;
    HAL_SPI_TransmitReceive(NRF_SPI, &tx, &rx, 1, 10);
    return rx;
}
static void nrf_write_reg(uint8_t reg, uint8_t v)
{
    csn_low(); spi_byte(W_REGISTER | reg); spi_byte(v); csn_high();
}
static uint8_t nrf_read_reg(uint8_t reg)
{
    uint8_t v;
    csn_low(); spi_byte(R_REGISTER | reg); v = spi_byte(NRF_NOP); csn_high();
    return v;
}
static uint8_t nrf_status(void)
{
    uint8_t s;
    csn_low(); s = spi_byte(NRF_NOP); csn_high();
    return s;
}
static void nrf_simple_cmd(uint8_t cmd)
{
    csn_low(); spi_byte(cmd); csn_high();
}
static void nrf_write_addr(uint8_t reg, const uint8_t *a)
{
    csn_low();
    spi_byte(W_REGISTER | reg);
    for (uint8_t i = 0; i < ADDR_LEN; i++) spi_byte(a[i]);
    csn_high();
}

/* ---- hardware init; returns 1 on success -------------------------------- */
static uint8_t nrf_init(void)
{
    ce_low(); csn_high();
    HAL_Delay(110);                              /* power-on settle */

    csn_low(); spi_byte(0x50); spi_byte(0x73); csn_high();  /* unlock clones */

    nrf_write_reg(REG_CONFIG,     0x0E);         /* 2-byte CRC, PWR_UP, PTX */
    HAL_Delay(5);
    nrf_write_reg(REG_EN_AA,      0x01);         /* auto-ack pipe0 */
    nrf_write_reg(REG_EN_RXADDR,  0x01);
    nrf_write_reg(REG_SETUP_AW,   0x03);         /* 5-byte address */
    nrf_write_reg(REG_SETUP_RETR, 0x55);         /* ARD 1500 us, 5 retries */
    nrf_write_reg(REG_RF_CH,      RF_CHANNEL);
    nrf_write_reg(REG_RF_SETUP,   0x26);         /* 250 kbps, 0 dBm (MAX) */
    nrf_write_reg(REG_FEATURE,    0x06);         /* EN_DPL | EN_ACK_PAY */
    nrf_write_reg(REG_DYNPD,      0x01);         /* dynamic payload on pipe0 */

    nrf_write_addr(REG_TX_ADDR,    PIPE_ADDR);
    nrf_write_addr(REG_RX_ADDR_P0, PIPE_ADDR);   /* P0 == TX so ACKs are heard */

    nrf_write_reg(REG_STATUS, 0x70);             /* clear all flags */
    nrf_simple_cmd(FLUSH_TX);
    nrf_simple_cmd(FLUSH_RX);

    return (nrf_read_reg(REG_CONFIG) == 0x0E) && (nrf_read_reg(REG_RF_SETUP) == 0x26);
}

/* ---- read a received ACK payload into g_ack_buf ------------------------- */
static uint8_t g_ack_buf[32];
static uint8_t g_ack_len = 0;

static void nrf_read_ack_payload(void)
{
    g_ack_len = 0;

    /* width of the payload waiting at the top of the RX FIFO */
    csn_low();
    spi_byte(R_RX_PL_WID);
    uint8_t w = spi_byte(NRF_NOP);
    csn_high();

    if (w == 0 || w > 32) {                      /* corrupt width → discard */
        nrf_simple_cmd(FLUSH_RX);
        return;
    }

    csn_low();
    spi_byte(R_RX_PAYLOAD);
    for (uint8_t i = 0; i < w; i++) g_ack_buf[i] = spi_byte(NRF_NOP);
    csn_high();
    g_ack_len = w;
}

/* ---- ARC_CNT (retries needed for the last TX) — link-quality proxy ------
 * The nRF24L01+ has no RSSI; OBSERVE_TX bits[3:0] count auto-retransmits
 * for the most recent send. 0 = clean link, 15 = maxed out (may have failed). */
static volatile uint8_t g_arc_cnt = 0;

/* ---- send a multi-byte payload; returns 1 if acknowledged --------------- */
static uint8_t nrf_send_payload(const uint8_t *data, uint8_t len)
{
    g_ack_len = 0;
    nrf_write_reg(REG_STATUS, 0x70);
    csn_low();
    spi_byte(W_TX_PAYLOAD);
    for (uint8_t i = 0; i < len; i++) spi_byte(data[i]);
    csn_high();

    ce_high(); delay_us(15); ce_low();           /* >= 10 us pulse triggers TX */

    uint32_t t0 = HAL_GetTick();
    uint8_t  st = 0;
    do {
        st = nrf_status();
        if (st & (STAT_TX_DS | STAT_MAX_RT)) break;
    } while ((HAL_GetTick() - t0) < 25);

    g_arc_cnt = nrf_read_reg(REG_OBSERVE_TX) & 0x0F;

    if (st & STAT_MAX_RT) {
        nrf_write_reg(REG_STATUS, STAT_MAX_RT);
        nrf_simple_cmd(FLUSH_TX);
        return 0;
    }

    /* TX acknowledged. If the receiver attached an ACK payload, RX_DR is set
     * and the data is waiting in the RX FIFO — pull it out before clearing. */
    if (st & STAT_RX_DR) {
        nrf_read_ack_payload();
    }
    nrf_write_reg(REG_STATUS, 0x70);
    return (st & STAT_TX_DS) ? 1 : 0;
}

/* ====== public API ======================================================== */
static uint8_t g_nrf_present = 0;

/* Counters readable in a debugger to confirm link activity */
volatile uint32_t g_nrf_ok   = 0;
volatile uint32_t g_nrf_fail = 0;

uint8_t nrf_telem_init(void)
{
    dwt_delay_init();
    for (uint8_t attempt = 0; attempt < 3; attempt++) {
        if (nrf_init()) {
            g_nrf_present = 1;
            return 1;
        }
        HAL_Delay(200);
    }
    /* Radio absent or wiring fault — rest of code continues normally */
    g_nrf_present = 0;
    return 0;
}

/* Retry count for the last completed TX (0-15) — link-quality proxy. */
uint8_t nrf_get_arc_cnt(void)
{
    return g_arc_cnt;
}

uint8_t nrf_telem_poll(const TelemetryPacket_t *pkt, ControlPacket_t *ctrl_out)
{
    if (!g_nrf_present) return 0;

    static uint32_t next = 0;
    uint32_t now = HAL_GetTick();
    if ((int32_t)(now - next) < 0) return 0;
    next = now + 50;                             /* 20 Hz */

    /* STM32 (LE) + packed struct → cast directly, no manual byte shuffle.
     * Adding a new field to TelemetryPacket_t needs no changes here. */
    uint8_t got = 0;
    if (nrf_send_payload((const uint8_t *)pkt, sizeof(*pkt))) {
        g_nrf_ok++;
        /* A control command may have ridden back in the ACK payload. */
        if (ctrl_out && g_ack_len == sizeof(ControlPacket_t)) {
            ControlPacket_t tmp;
            memcpy(&tmp, g_ack_buf, sizeof(tmp));
            if (tmp.magic == CTRL_MAGIC) {
                *ctrl_out = tmp;
                got = 1;
            }
        }
    } else {
        g_nrf_fail++;
    }
    return got;
}
