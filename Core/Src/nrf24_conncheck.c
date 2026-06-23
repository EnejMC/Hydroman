/* ============================================================================
 *  nRF24L01+  CONNECTION CHECK  —  STM32G483  (transmitter)
 *  ----------------------------------------------------------------------------
 *  Minimal link test. Sends ONE byte, counting 0,1,2,...,10,0,1,... once per
 *  second. The Raspberry Pi receiver prints each number. If the Pi shows a
 *  clean 0..10 loop, the radio link works. Nothing else (no PWM, no GPIO out,
 *  no command path) is involved.
 *
 *  Pins used (matches your schematic):
 *     SPI1 : PA5 SCK, PA6 MISO, PA7 MOSI  (AF5)
 *     CSN  : PB0  GPIO output, init HIGH
 *     CE   : PB1  GPIO output, init LOW
 *     IRQ  : PB2  wired but UNUSED (we poll). Leave it as a plain input.
 *
 *  CubeMX needs ONLY:
 *     - SPI1: Full-Duplex Master, 8-bit, MSB first, CPOL=Low CPHA=1Edge (mode0),
 *             NSS disabled/software, baud prescaler /32 (SCK <= ~5.3 MHz).
 *     - PB0: GPIO_Output, push-pull, default level HIGH.
 *     - PB1: GPIO_Output, push-pull, default level LOW.
 *  No timer, no other pins.
 *
 *  In main.c:  #include "nrf24_conncheck.h"
 *              nrf_check_init();           // once, after MX_SPI1_Init()
 *              while (1) { nrf_check_poll(); }
 * ========================================================================== */

#include "main.h"
#include <stdint.h>

extern SPI_HandleTypeDef hspi1;
#define NRF_SPI   (&hspi1)

/* ---- control pins ------------------------------------------------------- */
#define CSN_PORT  GPIOB
#define CSN_PIN   GPIO_PIN_0
#define CE_PORT   GPIOB
#define CE_PIN    GPIO_PIN_1

/* ---- shared protocol (MUST match the Pi) -------------------------------- */
#define ADDR_LEN     5
static const uint8_t PIPE_ADDR[ADDR_LEN] = {0x31,0x4E,0x6F,0x64,0x65};
#define RF_CHANNEL   76

/* ---- nRF24 commands / registers ----------------------------------------- */
#define R_REGISTER     0x00
#define W_REGISTER     0x20
#define W_TX_PAYLOAD   0xA0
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

#define STAT_TX_DS   (1u<<5)
#define STAT_MAX_RT  (1u<<4)

/* ---- pin helpers -------------------------------------------------------- */
static inline void csn_low (void){ HAL_GPIO_WritePin(CSN_PORT,CSN_PIN,GPIO_PIN_RESET);}
static inline void csn_high(void){ HAL_GPIO_WritePin(CSN_PORT,CSN_PIN,GPIO_PIN_SET);}
static inline void ce_low  (void){ HAL_GPIO_WritePin(CE_PORT, CE_PIN, GPIO_PIN_RESET);}
static inline void ce_high (void){ HAL_GPIO_WritePin(CE_PORT, CE_PIN, GPIO_PIN_SET);}

/* ---- deterministic us delay (DWT) for the CE pulse ---------------------- */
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
    csn_low(); spi_byte(W_REGISTER|reg); spi_byte(v); csn_high();
}
static uint8_t nrf_read_reg(uint8_t reg)
{
    csn_low(); spi_byte(R_REGISTER|reg); uint8_t v = spi_byte(NRF_NOP); csn_high();
    return v;
}
static uint8_t nrf_status(void)
{
    csn_low(); uint8_t s = spi_byte(NRF_NOP); csn_high();
    return s;
}
static void nrf_simple_cmd(uint8_t cmd)
{
    csn_low(); spi_byte(cmd); csn_high();
}
static void nrf_write_addr(uint8_t reg, const uint8_t *a)
{
    csn_low(); spi_byte(W_REGISTER|reg);
    for (uint8_t i=0;i<ADDR_LEN;i++) spi_byte(a[i]);
    csn_high();
}

/* ---- init: returns 1 if the chip reads back correctly ------------------- */
static uint8_t nrf_init(void)
{
    ce_low(); csn_high();
    HAL_Delay(110);                         /* power-on settle */

    csn_low(); spi_byte(0x50); spi_byte(0x73); csn_high();  /* unlock clones */

    nrf_write_reg(REG_CONFIG, 0x0E);        /* 2-byte CRC, PWR_UP, PTX */
    HAL_Delay(5);
    nrf_write_reg(REG_EN_AA,      0x01);    /* auto-ack pipe0 (delivery confirm) */
    nrf_write_reg(REG_EN_RXADDR,  0x01);
    nrf_write_reg(REG_SETUP_AW,   0x03);    /* 5-byte address */
    nrf_write_reg(REG_SETUP_RETR, 0x55);    /* ARD 1500us, 5 retries */
    nrf_write_reg(REG_RF_CH,      RF_CHANNEL);
    nrf_write_reg(REG_RF_SETUP,   0x22);    /* 250kbps, -12dBm (close bench) */
    nrf_write_reg(REG_FEATURE,    0x04);    /* EN_DPL (dynamic length), no ACK payload */
    nrf_write_reg(REG_DYNPD,      0x01);

    nrf_write_addr(REG_TX_ADDR,    PIPE_ADDR);
    nrf_write_addr(REG_RX_ADDR_P0, PIPE_ADDR);  /* P0 == TX so ACKs are heard */

    nrf_write_reg(REG_STATUS, 0x70);        /* clear flags */
    nrf_simple_cmd(FLUSH_TX);
    nrf_simple_cmd(FLUSH_RX);

    return (nrf_read_reg(REG_CONFIG)==0x0E) && (nrf_read_reg(REG_RF_SETUP)==0x22);
}

/* ---- send one byte; return 1 if acknowledged (link OK), 0 if not -------- */
static uint8_t nrf_send_byte(uint8_t value)
{
    nrf_write_reg(REG_STATUS, 0x70);
    csn_low(); spi_byte(W_TX_PAYLOAD); spi_byte(value); csn_high();

    ce_high(); delay_us(15); ce_low();      /* >=10us pulse triggers TX */

    uint32_t t0 = HAL_GetTick();
    uint8_t st = 0;
    do {
        st = nrf_status();
        if (st & (STAT_TX_DS | STAT_MAX_RT)) break;
    } while ((HAL_GetTick() - t0) < 25);

    if (st & STAT_MAX_RT) {                  /* not acknowledged */
        nrf_write_reg(REG_STATUS, STAT_MAX_RT);
        nrf_simple_cmd(FLUSH_TX);
        return 0;
    }
    nrf_write_reg(REG_STATUS, 0x70);
    return (st & STAT_TX_DS) ? 1 : 0;
}

/* ====== public glue ====================================================== */
/* These are visible in a debugger so you can confirm activity without a UART:
 *   g_value : the number currently being sent (0..10)
 *   g_ok    : packets the Pi acknowledged
 *   g_fail  : packets that got no ack (link/wiring/power problem)            */
volatile uint8_t  g_value = 0;
volatile uint32_t g_ok = 0, g_fail = 0;

void nrf_check_init(void)
{
    dwt_delay_init();
    while (!nrf_init()) {
        HAL_Delay(500);                      /* stuck here => SPI/wiring/power */
    }
}

void nrf_check_poll(void)
{
    static uint32_t next = 0;
    uint32_t now = HAL_GetTick();
    if ((int32_t)(now - next) < 0) return;
    next = now + 1000;                       /* once per second */

    if (nrf_send_byte(g_value)) g_ok++; else g_fail++;

    g_value++;
    if (g_value > 10) g_value = 0;           /* loop 0..10 */
}
