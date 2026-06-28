/*
 * pico_bridge.ino — nRF24 RX → USB-CDC bridge for Raspberry Pi Pico WH
 *
 * Receives the 10-byte telemetry packet from the STM32G483 and forwards it
 * as an ASCII CSV line over USB serial (115200 baud) once per packet.
 *
 * Packet from STM32 (little-endian uint16_t × 5):
 *   [0..1]  iac_mA    — AC input current, mA
 *   [2..3]  ibat_mA   — battery current, mA
 *   [4..5]  vac_mV    — AC input voltage, mV
 *   [6..7]  vbat_mV   — battery voltage, mV
 *   [8..9]  temp_cdeg — temperature × 10 °C, signed int16 (0xFFFF = error)
 *
 * CSV output (one line per received packet):
 *   iac_mA,ibat_mA,vac_mV,vbat_mV,temp_C\n
 *   e.g.: 1250,4800,8500,12400,23.5\n
 *         1250,4800,8500,12400,ERR\n   (sensor error)
 *
 * Wiring (SPI0, verify against your board):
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
 * Board: Raspberry Pi Pico (rp2040:rp2040:rpipico)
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

/* ---- packet layout (matches STM32 TelemetryPacket_t) -------------------- */
#define PKT_LEN  18
#pragma pack(push, 1)
typedef struct {
    uint16_t iac_mA;
    uint16_t ibat_mA;
    uint16_t vac_mV;
    uint16_t vbat_mV;
    uint16_t temp_cdeg;    /* interpret as int16_t; 0xFFFF = sensor error */
    uint16_t pressH_mbar;  /* H2 pressure sensor, raw ADC mV */
    uint16_t fan1_pwm;     /* fan 1 duty (%) */
    uint16_t Tmotor_cdeg;  /* motor temp sensor, raw ADC mV */
    uint16_t extra_value;
} TelemetryPacket_t;
#pragma pack(pop)

/* ---- status LED ---------------------------------------------------------- */
#define LED_PIN  LED_BUILTIN   /* Pico W/WH: CYW43 GPIO; standard Pico: GP25 */

static bool radio_ok = false;

void setup() {
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    Serial.begin(115200);
    /* Wait for USB-CDC host to attach (up to 5 s) */
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0) < 5000) { delay(10); }

    /* SPI0 on Pico: SCK=GP2, MOSI=GP3, MISO=GP4
     * Do NOT call SPI.setCS() — RF24 bit-bangs CSN itself via GPIO.
     * Letting hardware SPI also drive CSN would conflict. */
    SPI.setRX(4);
    SPI.setTX(3);
    SPI.setSCK(2);
    SPI.begin();

    if (!radio.begin(&SPI)) {
        radio_ok = false;
        /* Keep reporting so we don't miss this message */
    } else {
        radio.setChannel(RF_CHANNEL);
        radio.setDataRate(RF24_250KBPS);
        radio.setPALevel(RF24_PA_LOW);
        radio.setCRCLength(RF24_CRC_16);
        radio.enableDynamicPayloads();
        radio.setAutoAck(true);

        radio.openReadingPipe(1, PIPE_ADDR);
        radio.startListening();

        radio_ok = true;
        digitalWrite(LED_PIN, HIGH);
    }
}

static uint32_t g_rx_count = 0;

void loop() {
    /* Heartbeat every 2 s — always printed so host can diagnose */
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

        /* Print CSV: iac_mA,ibat_mA,vac_mV,vbat_mV,temp_C,pressH_mV,fan1_pct,Tmotor_mV,extra */
        Serial.print(pkt.iac_mA);    Serial.print(',');
        Serial.print(pkt.ibat_mA);   Serial.print(',');
        Serial.print(pkt.vac_mV);    Serial.print(',');
        Serial.print(pkt.vbat_mV);   Serial.print(',');

        int16_t temp_raw = (int16_t)pkt.temp_cdeg;
        if (pkt.temp_cdeg == 0xFFFF) {
            Serial.print("ERR");
        } else {
            Serial.print(temp_raw / 10);
            Serial.print('.');
            Serial.print(abs(temp_raw % 10));
        }
        Serial.print(',');
        Serial.print(pkt.pressH_mbar); Serial.print(',');
        Serial.print(pkt.fan1_pwm);    Serial.print(',');
        Serial.print(pkt.Tmotor_cdeg); Serial.print(',');
        Serial.println(pkt.extra_value);

        /* Blink on each received packet */
        digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    }
}
