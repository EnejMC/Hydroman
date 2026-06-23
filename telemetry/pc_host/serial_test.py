"""
serial_test.py — quick verify that the Pico bridge is sending CSV

Usage:
    python serial_test.py          # auto-detects Pico COM port
    python serial_test.py COM5     # explicit port

Expected output per line:
    iac_mA,ibat_mA,vac_mV,vbat_mV,temp_C
    e.g.: 1250,4800,8500,12400,23.5

Press Ctrl+C to stop.
"""

import sys
import serial
import serial.tools.list_ports


def find_pico_port():
    """Find the Pico CDC port by VID:PID (2E8A:000A = Pico running firmware)."""
    for p in serial.tools.list_ports.comports():
        if p.vid == 0x2E8A:
            print(f"Found Pico on {p.device} ({p.description})")
            return p.device
    return None


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else find_pico_port()
    if port is None:
        print("ERROR: Pico CDC port not found. Is the bridge firmware flashed?")
        print("Available ports:")
        for p in serial.tools.list_ports.comports():
            print(f"  {p.device}: {p.description}  VID={p.vid:#06x} PID={p.pid:#06x}")
        sys.exit(1)

    print(f"Connecting to {port} at 115200 baud...")
    with serial.Serial(port, 115200, timeout=2) as ser:
        print("Listening. Ctrl+C to stop.\n")
        while True:
            line = ser.readline().decode("ascii", errors="replace").strip()
            if not line:
                continue
            if line.startswith("OK:") or line.startswith("ERR:"):
                print(f"[PICO] {line}")
                continue

            parts = line.split(",")
            if len(parts) != 5:
                print(f"[BAD]  {line}")
                continue

            iac, ibat, vac, vbat, temp = parts
            print(
                f"IAC={iac:>5} mA  "
                f"IBAT={ibat:>5} mA  "
                f"VAC={vac:>5} mV  "
                f"VBAT={vbat:>5} mV  "
                f"T={temp:>6} °C"
            )


if __name__ == "__main__":
    main()
