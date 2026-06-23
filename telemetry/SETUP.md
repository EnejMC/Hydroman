# Telemetry stack — setup on a new PC

## What you need

**Hardware**
- Raspberry Pi Pico WH (pre-soldered headers)
- nRF24L01+ module (2.4 GHz radio)
- 10–100 µF electrolytic + 100 nF ceramic cap across nRF24 VCC/GND (at the module)
- Jumper wires

**Software**
- Python 3.8 or newer
- The `telemetry/` folder from this repo

---

## 1. Wire the nRF24 to the Pico WH

| nRF24 pin | Pico WH pin | GPIO |
|-----------|-------------|------|
| VCC       | Pin 36      | 3V3  |
| GND       | Any GND     | —    |
| SCK       | Pin 4       | GP2  |
| MOSI      | Pin 5       | GP3  |
| MISO      | Pin 6       | GP4  |
| CSN       | Pin 7       | GP5  |
| CE        | Pin 9       | GP6  |
| IRQ       | not connected | —  |

> **Power:** 3.3 V only — never 5 V. Put the decoupling cap right at the module pins.

---

## 2. Flash the Pico

The compiled firmware is already in `pico_bridge/pico_bridge/build/pico_bridge.ino.uf2`.
No Arduino IDE or arduino-cli needed on the new PC.

1. Hold the **BOOTSEL** button on the Pico and plug it into USB.
2. It appears as a USB drive named **RPI-RP2**.
3. Copy `pico_bridge.ino.uf2` onto that drive.
4. The Pico reboots automatically and appears as a virtual COM port (COMx on Windows, /dev/ttyACMx on Linux).

> If you need to **recompile** (e.g. pin change), install arduino-cli — see [Recompile from source](#recompile-from-source) below.

---

## 3. Install Python dependencies

```
pip install pyserial opendaq
```

---

## 4. Run

### Quick terminal monitor (no openDAQ needed)

```
python telemetry/pc_host/monitor.py
```

Auto-detects the Pico COM port. Shows live values in the terminal.

### Full openDAQ host (for DewesoftX)

```
python telemetry/pc_host/opendaq_host.py
```

Then in DewesoftX add **both** connections:
- `daq.ns://127.0.0.1:7420`
- `daq.opcua://127.0.0.1:4840`

### Explicit COM port (if auto-detect fails)

```
python telemetry/pc_host/monitor.py COM5
python telemetry/pc_host/opendaq_host.py COM5
```

On Linux: replace `COM5` with `/dev/ttyACM0` (or whichever `dmesg` shows).

---

## Recompile from source

Only needed if you change the Pico firmware.

**1. Download arduino-cli**

Windows: https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_Windows_64bit.zip  
Extract `arduino-cli.exe` anywhere, e.g. `C:\tools\arduino-cli.exe`.

Linux/macOS:
```
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh
```

**2. Install the arduino-pico core and RF24 library**

```
arduino-cli config init
arduino-cli config set board_manager.additional_urls \
  "https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json"
arduino-cli core update-index
arduino-cli core install rp2040:rp2040
arduino-cli lib install "RF24"
```

**3. Compile**

```
arduino-cli compile --fqbn rp2040:rp2040:rpipicow \
  --output-dir telemetry/pico_bridge/pico_bridge/build \
  telemetry/pico_bridge/pico_bridge
```

**4. Flash** (Pico must be plugged in normally, not BOOTSEL)

```
arduino-cli upload --fqbn rp2040:rp2040:rpipicow --port COM7 \
  --input-dir telemetry/pico_bridge/pico_bridge/build \
  telemetry/pico_bridge/pico_bridge
```

Replace `COM7` with the actual port.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---------|-------------|-----|
| `ERR:RADIO_INIT_FAIL` in monitor | nRF24 wiring wrong or missing cap | Re-check pins; add cap |
| `HB:OK rx=0` forever | STM32 not transmitting or different channel/address | Verify STM32 firmware is running; check nRF24 on STM32 side |
| COM port not found | Pico in BOOTSEL mode or driver missing | Unplug/replug without BOOTSEL; install RP2040 USB driver on Windows |
| Values all zero | ADC not enabled on STM32 side | Normal at cold start; wait a few seconds |
