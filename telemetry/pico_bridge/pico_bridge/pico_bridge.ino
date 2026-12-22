/*
 * pico_bridge.ino — nRF24 RX → USB-CDC bridge for Raspberry Pi Pico WH
 *
 * Receives the 25-byte telemetry packet from the STM32G483 and forwards it
 * as an ASCII CSV line over USB serial (115200 baud) once per packet.
 *
 * Also relays control commands the PC types back to the STM32 by attaching
 * them to the nRF24 auto-ACK (ACK payload). See "control" section below.
 *
 * Packet from STM32 (little-endian, #pragma pack(1), 25 bytes):
 *   [0..1]   iac_mA          — AC input current, mA
 *   [2..3]   ibat_mA         — battery current, mA
 *   [4..5]   vac_mV          — AC input voltage, mV
 *   [6..7]   vbat_mV         — battery voltage, mV
 *   [8..9]   iset_mA         — input current setpoint, mA
 *   [10]     temp_cdeg       — MLX temp, whole °C uint8 (0xFF = error)
 *   [11..12] pressH_mbar     — H2 pressure, mbar
 *   [13..14] fan1_pwm        — fan 1 duty cycle (raw CCR count)
 *   [15]     Tmotor_cdeg     — motor NTC temp, whole °C uint8
 *   [16..17] reset_cause     — RCC reset-cause bitmask (bit0=IWDG reset)
 *   [18..19] max_iset_mA     — applied input-current ceiling
 *   [20..21] purge_period_ms — applied time between purges
 *   [22..23] purge_time_ms   — applied valve-open duration
 *   [24]     arc_cnt         — auto-retransmit count of PREVIOUS TX (0-15);
 *                              link-quality proxy — nRF24L01+ has no RSSI
 *
 * CSV output (14 fields per line):
 *   iac,ibat,vac,vbat,iset,temp_C,pressH,fan1,tmotor,reset_cause,max_iset,pperiod,ptime,arc_cnt\n
 *
 * Control input (PC → this bridge → STM32), one command per line:
 *   iset <mA>     set max input-current ceiling
 *   pp   <ms>     set purge period
 *   pt   <ms>     set purge (valve-open) time
 * Ranges are clamped on the STM32; commands ride the next ACK to the board.
 *
 * Wiring (SPI0):
 *   nRF24 SCK  → GP2
 *   nRF24 MOSI → GP3
 *   nRF24 MISO → GP4
 *   nRF24 CSN  → GP5
 *   nRF24 CE   → GP6
 *   nRF24 VCC  → 3V3 (pin 36)
 *   nRF24 GND  → GND
 *   Add 10–100 µF + 100 nF cap across VCC/GND at the module.
 *
 * Radio config (must match STM32 transmitter exactly):
 *   Channel: 76 | Speed: 250 kbps | CRC: 16-bit
 *   Address: 0x31 0x4E 0x6F 0x64 0x65 ("1Node")
 *   Dynamic payloads: ON | Auto-ack: ON | PA: MAX (0 dBm)
 *
 * Board: Raspberry Pi Pico W (rp2040:rp2040:rpipicow)
 * Core:  earlephilhower/arduino-pico
 * Lib:   RF24 by nRF24 (TMRh20)
 */

#include <SPI.h>
#include <RF24.h>
#include <string.h>
#include <stdlib.h>

/* ---- radio pin assignment ------------------------------------------------ */
#define PIN_CE   6
#define PIN_CSN  5

RF24 radio(PIN_CE, PIN_CSN);

/* ---- shared protocol (must match STM32) ---------------------------------- */
static const uint8_t PIPE_ADDR[5] = {0x31, 0x4E, 0x6F, 0x64, 0x65};
#define RF_CHANNEL  76

/* ---- packet layout (must match STM32 TelemetryPacket_t exactly) ---------- */
#define PKT_LEN  25
#pragma pack(push, 1)
typedef struct {
    uint16_t iac_mA;
    uint16_t ibat_mA;
    uint16_t vac_mV;
    uint16_t vbat_mV;
    uint16_t iset_mA;
    uint8_t  temp_cdeg;    /* whole °C; 0xFF = sensor error */
    uint16_t pressH_mbar;
    uint16_t fan1_pwm;
    uint8_t  Tmotor_cdeg;  /* whole °C */
    uint16_t reset_cause;  /* RCC reset-cause bitmask, bit0=IWDG */
    uint16_t max_iset_mA;      /* applied setpoints (echoed for confirmation) */
    uint16_t purge_period_ms;
    uint16_t purge_time_ms;
    uint8_t  arc_cnt;      /* retries for PREVIOUS TX (0-15); link-quality proxy */
} TelemetryPacket_t;
#pragma pack(pop)

/* ---- control packet (this bridge → STM32 via ACK payload) --------------- */
/* Must match STM32 ControlPacket_t exactly. */
#define CTRL_MAGIC        0xC5
#define CTRL_MASK_ISET    0x01
#define CTRL_MASK_PPERIOD 0x02
#define CTRL_MASK_PTIME   0x04
#define CTRL_RESEND       6    /* re-attach to this many ACKs for reliability */

#pragma pack(push, 1)
typedef struct {
    uint8_t  magic;
    uint8_t  mask;
    uint16_t max_iset_mA;
    uint16_t purge_period_ms;
    uint16_t purge_time_ms;
} ControlPacket_t;
#pragma pack(pop)

static ControlPacket_t g_ctrl = { CTRL_MAGIC, 0, 0, 0, 0 };
static int  g_ctrl_resend = 0;   /* >0 while the pending command is re-sent */
static char g_line[48];          /* USB command line accumulator */
static uint8_t g_line_len = 0;

/* ---- status LED ---------------------------------------------------------- */
#define LED_PIN  LED_BUILTIN

static bool radio_ok = false;

void setup() {
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    Serial.begin(115200);
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0) < 5000) { delay(10); }

    SPI.setRX(4);
    SPI.setTX(3);
    SPI.setSCK(2);
    SPI.begin();

    if (!radio.begin(&SPI)) {
        radio_ok = false;
    } else {
        radio.setChannel(RF_CHANNEL);
        radio.setDataRate(RF24_250KBPS);
        radio.setPALevel(RF24_PA_MAX);
        radio.setCRCLength(RF24_CRC_16);
        radio.enableDynamicPayloads();
        radio.setAutoAck(true);
        radio.enableAckPayload();   /* let us send control back on the ACK */

        radio.openReadingPipe(1, PIPE_ADDR);
        radio.startListening();
        radio.flush_rx();   /* discard any stale FIFO data from startup */

        radio_ok = true;
        digitalWrite(LED_PIN, HIGH);
    }
}

static uint32_t g_rx_count = 0;

/* Parse one "<key> <value>" command from the PC and stage it for TX. */
static void apply_usb_command(char *line) {
    char *key = strtok(line, " \t");
    char *val = strtok(NULL, " \t");
    if (!key || !val) return;

    long v = atol(val);
    if (v < 0)      v = 0;
    if (v > 65535L) v = 65535L;

    if      (strcmp(key, "iset") == 0) { g_ctrl.max_iset_mA     = (uint16_t)v; g_ctrl.mask |= CTRL_MASK_ISET;    }
    else if (strcmp(key, "pp")   == 0) { g_ctrl.purge_period_ms = (uint16_t)v; g_ctrl.mask |= CTRL_MASK_PPERIOD; }
    else if (strcmp(key, "pt")   == 0) { g_ctrl.purge_time_ms   = (uint16_t)v; g_ctrl.mask |= CTRL_MASK_PTIME;   }
    else return;   /* unknown key — ignore */

    g_ctrl.magic   = CTRL_MAGIC;
    g_ctrl_resend  = CTRL_RESEND;   /* attach to the next few ACKs */
}

/* Drain USB serial, assembling newline-terminated command lines. */
static void poll_usb_commands(void) {
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\r') continue;
        if (c == '\n') {
            g_line[g_line_len] = '\0';
            if (g_line_len > 0) apply_usb_command(g_line);
            g_line_len = 0;
        } else if (g_line_len < sizeof(g_line) - 1) {
            g_line[g_line_len++] = c;
        }
    }
}

void loop() {
    poll_usb_commands();

    static unsigned long last_hb = 0;
    if (millis() - last_hb >= 2000) {
        last_hb = millis();
        if (!radio_ok) {
            Serial.println("ERR:RADIO_INIT_FAIL");
        } else {
            Serial.print("HB:OK rx=");
            Serial.println(g_rx_count);
        }
    }

    if (!radio_ok) {
        digitalWrite(LED_PIN, !digitalRead(LED_PIN));
        delay(200);
        return;
    }

    if (radio.available()) {
        TelemetryPacket_t pkt;
        radio.read(&pkt, PKT_LEN);
        g_rx_count++;

        /* If a command is pending, attach it so it rides the NEXT ACK back
         * to the STM32. Re-sent CTRL_RESEND times to survive packet loss. */
        if (g_ctrl_resend > 0 && g_ctrl.mask != 0) {
            radio.writeAckPayload(1, &g_ctrl, sizeof(g_ctrl));
            if (--g_ctrl_resend == 0) g_ctrl.mask = 0;
        }

        /* CSV: iac,ibat,vac,vbat,iset,temp,pressH,fan1,tmotor,reset_cause,max_iset,pperiod,ptime,arc_cnt */
        Serial.print(pkt.iac_mA);       Serial.print(',');
        Serial.print(pkt.ibat_mA);      Serial.print(',');
        Serial.print(pkt.vac_mV);       Serial.print(',');
        Serial.print(pkt.vbat_mV);      Serial.print(',');
        Serial.print(pkt.iset_mA);      Serial.print(',');

        if (pkt.temp_cdeg == 0xFF) {
            Serial.print("ERR");
        } else {
            Serial.print(pkt.temp_cdeg);
        }
        Serial.print(',');

        Serial.print(pkt.pressH_mbar);  Serial.print(',');
        Serial.print(pkt.fan1_pwm);     Serial.print(',');
        Serial.print(pkt.Tmotor_cdeg);  Serial.print(',');
        Serial.print(pkt.reset_cause);  Serial.print(',');
        Serial.print(pkt.max_iset_mA);  Serial.print(',');
        Serial.print(pkt.purge_period_ms); Serial.print(',');
        Serial.print(pkt.purge_time_ms);   Serial.print(',');
        Serial.println(pkt.arc_cnt);

        digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    }
}
