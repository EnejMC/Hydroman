/*
 * pico_bridge.ino — nRF24 RX → USB-CDC bridge for Raspberry Pi Pico WH
 *
 * Receives the 18-byte telemetry packet from the STM32G483 and forwards it
 * as an ASCII CSV line over USB serial (115200 baud) once per packet.
 *
 * Packet from STM32 (little-endian, #pragma pack(1), 18 bytes):
 *   [0..1]   iac_mA      — AC input current, mA
 *   [2..3]   ibat_mA     — battery current, mA
 *   [4..5]   vac_mV      — AC input voltage, mV
 *   [6..7]   vbat_mV     — battery voltage, mV
 *   [8..9]   iset_mA     — input current setpoint, mA
 *   [10]     temp_cdeg   — MLX temp, whole °C uint8 (0xFF = error)
 *   [11..12] pressH_mbar — H2 pressure, mbar
 *   [13..14] fan1_pwm    — fan 1 duty cycle (raw CCR count)
 *   [15]     Tmotor_cdeg — motor NTC temp, whole °C uint8
 *   [16..17] reset_cause — RCC reset-cause bitmask (bit0=IWDG watchdog reset)
 *
 * CSV output (10 fields per line):
 *   iac,ibat,vac,vbat,iset,temp_C,pressH,fan1,tmotor,reset_cause\n
 *   e.g.: 1250,4800,8500,12400,2000,43,350,1000,38,0\n
 *         1250,4800,8500,12400,2000,ERR,350,1000,38,1\n  (temp err + IWDG reset)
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
 *   Dynamic payloads: ON | Auto-ack: ON | PA: LOW
 *
 * Board: Raspberry Pi Pico W (rp2040:rp2040:rpipicow)
 * Core:  earlephilhower/arduino-pico
 * Lib:   RF24 by nRF24 (TMRh20)
 */

#include <SPI.h>
#include <RF24.h>

/* ---- radio pin assignment ------------------------------------------------ */
#define PIN_CE   6
#define PIN_CSN  5

RF24 radio(PIN_CE, PIN_CSN);

/* ---- shared protocol (must match STM32) ---------------------------------- */
static const uint8_t PIPE_ADDR[5] = {0x31, 0x4E, 0x6F, 0x64, 0x65};
#define RF_CHANNEL  76

/* ---- packet layout (must match STM32 TelemetryPacket_t exactly) ---------- */
#define PKT_LEN  18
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
} TelemetryPacket_t;
#pragma pack(pop)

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
        radio.setPALevel(RF24_PA_LOW);
        radio.setCRCLength(RF24_CRC_16);
        radio.enableDynamicPayloads();
        radio.setAutoAck(true);

        radio.openReadingPipe(1, PIPE_ADDR);
        radio.startListening();
        radio.flush_rx();   /* discard any stale FIFO data from startup */

        radio_ok = true;
        digitalWrite(LED_PIN, HIGH);
    }
}

static uint32_t g_rx_count = 0;

void loop() {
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
        uint8_t sz = radio.getDynamicPayloadSize();
        if (sz != PKT_LEN) {
            radio.flush_rx();
            return;
        }
        TelemetryPacket_t pkt;
        radio.read(&pkt, PKT_LEN);
        g_rx_count++;

        /* CSV: iac,ibat,vac,vbat,iset,temp,pressH,fan1,tmotor,reset_cause */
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
        Serial.println(pkt.reset_cause);

        digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    }
}
