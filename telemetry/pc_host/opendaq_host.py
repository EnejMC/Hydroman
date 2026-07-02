"""
opendaq_host.py — Pico CSV bridge → openDAQ → DewesoftX

Reads the Pico USB-CDC serial port (ASCII CSV, 1 Hz) and publishes 5 signals
via openDAQ native streaming + OPC UA so DewesoftX can connect.

Signals (Float64):
    iac_mA      — AC input current    [mA]
    ibat_mA     — battery current     [mA]
    vac_mV      — AC input voltage    [mV]
    vbat_mV     — battery voltage     [mV]
    iset_mA     — input current setpt [mA]
    temp_C      — MLX object temp     [°C]   (NaN on sensor error)
    pressH_mbar — H2 pressure         [mbar]
    fan1_pwm    — fan 1 PWM count
    Tmotor_cdeg — motor NTC temp      [°C]
    reset_cause — RCC reset-cause bitmask (bit0=IWDG watchdog reset)
    max_iset_mA     — applied input-current ceiling  [mA]
    purge_period_ms — applied purge period           [ms]
    purge_time_ms   — applied purge (valve-open) time [ms]
    arc_cnt         — retries for previous TX (0-15); link-quality proxy

DewesoftX — add BOTH connections:
    daq.ns://127.0.0.1:7420       (native streaming — actual data)
    daq.opcua://127.0.0.1:4840    (OPC UA — device tree)

Usage:
    python opendaq_host.py          # auto-detect Pico (VID 0x2E8A)
    python opendaq_host.py COM5     # explicit port
"""

import sys
import time
import threading
import math
import serial
import serial.tools.list_ports
import opendaq as daq


# ---------------------------------------------------------------------------
# Signal map: one MockSignal per channel
# ---------------------------------------------------------------------------
CHANNEL_DEFS = [
    # (attribute_name,  unit,  description)
    ("iac_mA",       "mA",   "AC input current"),
    ("ibat_mA",      "mA",   "Battery current"),
    ("vac_mV",       "mV",   "AC input voltage"),
    ("vbat_mV",      "mV",   "Battery voltage"),
    ("iset_mA",      "mA",   "Input current setpoint"),
    ("temp_C",       "degC", "Object temperature (MLX90614)"),
    ("pressH_mbar",  "mbar", "H2 pressure"),
    ("fan1_pwm",     "",     "Fan 1 PWM count"),
    ("Tmotor_cdeg",  "degC", "Motor temperature (NTC)"),
    ("reset_cause",  "",     "Reset cause bitmask (bit0=IWDG)"),
    ("max_iset_mA",     "mA", "Applied max input-current setpoint"),
    ("purge_period_ms", "ms", "Applied purge period"),
    ("purge_time_ms",   "ms", "Applied purge time"),
    ("arc_cnt",         "",   "Link retries for previous TX (0-15)"),
]


class Channels:
    """Holds one MockSignal per channel; call push(name, value) to send."""

    def __init__(self):
        self._signals: dict[str, daq.MockSignal] = {}
        for name, unit, desc in CHANNEL_DEFS:
            ms = daq.MockSignal()
            ms.signal.name = name
            self._signals[name] = ms

    def push(self, name: str, value: float):
        ms = self._signals.get(name)
        if ms is None:
            return
        if math.isnan(value):
            return          # skip NaN — openDAQ Float64 doesn't have a NaN packet type here
        ms.add_data([value])

    @property
    def all_signals(self):
        return {name: ms.signal for name, ms in self._signals.items()}


# ---------------------------------------------------------------------------
# Serial reader — runs in a daemon thread
# ---------------------------------------------------------------------------

class PicoBridge:
    def __init__(self, port: str, channels: Channels):
        self._port = port
        self._channels = channels
        self._stop = threading.Event()

    def start(self):
        t = threading.Thread(target=self._run, daemon=True, name="pico-serial")
        t.start()

    def stop(self):
        self._stop.set()

    def _run(self):
        print(f"[serial] opening {self._port} at 115200 baud")
        while not self._stop.is_set():
            try:
                with serial.Serial(self._port, 115200, timeout=1) as ser:
                    print("[serial] connected")
                    while not self._stop.is_set():
                        raw = ser.readline()
                        if not raw:
                            continue
                        line = raw.decode("ascii", errors="replace").strip()
                        self._dispatch(line)
            except serial.SerialException as e:
                print(f"[serial] {e} — retrying in 2 s")
                time.sleep(2)

    def _dispatch(self, line: str):
        if not line:
            return
        if line.startswith("OK:") or line.startswith("ERR:"):
            print(f"[pico]   {line}")
            return

        parts = line.split(",")
        if len(parts) != 14:
            print(f"[bad]    {line!r}")
            return

        try:
            iac    = float(parts[0])
            ibat   = float(parts[1])
            vac    = float(parts[2])
            vbat   = float(parts[3])
            iset   = float(parts[4])
            temp_s = parts[5].strip()
            temp   = float("nan") if temp_s == "ERR" else float(temp_s)
            pressH = float(parts[6])
            fan1   = float(parts[7])
            tmotor = float(parts[8])
            reset_cause  = float(parts[9])
            max_iset     = float(parts[10])
            purge_period = float(parts[11])
            purge_time   = float(parts[12])
            arc_cnt      = float(parts[13].strip())
        except ValueError:
            print(f"[parse]  {line!r}")
            return

        self._channels.push("iac_mA",      iac)
        self._channels.push("ibat_mA",     ibat)
        self._channels.push("vac_mV",      vac)
        self._channels.push("vbat_mV",     vbat)
        self._channels.push("iset_mA",     iset)
        self._channels.push("temp_C",      temp)
        self._channels.push("pressH_mbar", pressH)
        self._channels.push("fan1_pwm",    fan1)
        self._channels.push("Tmotor_cdeg", tmotor)
        self._channels.push("reset_cause", reset_cause)
        self._channels.push("max_iset_mA",     max_iset)
        self._channels.push("purge_period_ms", purge_period)
        self._channels.push("purge_time_ms",   purge_time)
        self._channels.push("arc_cnt",         arc_cnt)

        print(
            f"IAC={iac:>6.0f} mA  "
            f"IBAT={ibat:>6.0f} mA  "
            f"VAC={vac:>6.0f} mV  "
            f"VBAT={vbat:>6.0f} mV  "
            f"ISET={iset:>6.0f} mA  "
            f"T={'ERR' if math.isnan(temp) else f'{temp:.0f}'} °C  "
            f"PRESS={pressH:>5.0f} mbar  "
            f"FAN={fan1:>5.0f}  "
            f"TMOTOR={tmotor:>3.0f} °C  "
            f"RST={'IWDG' if int(reset_cause) & 0x01 else int(reset_cause)}  "
            f"ARC={arc_cnt:>2.0f}/15"
        )


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

def find_pico_port() -> str | None:
    for p in serial.tools.list_ports.comports():
        if p.vid == 0x2E8A:   # Raspberry Pi VID
            print(f"[auto]   Pico found on {p.device}  ({p.description})")
            return p.device
    return None


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else find_pico_port()
    if port is None:
        print("ERROR: Pico CDC port not found.")
        print("Available ports:")
        for p in serial.tools.list_ports.comports():
            print(f"  {p.device}: {p.description}  VID={p.vid:#06x}")
        sys.exit(1)

    # openDAQ setup
    instance = daq.Instance()
    channels = Channels()

    # Start servers (add OPC UA before native streaming is optional; structure last)
    instance.add_server("OpenDAQOPCUA", None)           # :4840
    instance.add_server("OpenDAQNativeStreaming", None) # :7420

    print()
    print("openDAQ servers running:")
    print("  daq.ns://127.0.0.1:7420     ← add this in DewesoftX (data stream)")
    print("  daq.opcua://127.0.0.1:4840  ← add this in DewesoftX (device tree)")
    print()
    print(f"Signals: {', '.join(name for name, *_ in CHANNEL_DEFS)}")
    print()

    # Start serial reader
    bridge = PicoBridge(port, channels)
    bridge.start()

    print("Running. Ctrl+C to stop.\n")
    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        bridge.stop()
        print("\nStopped.")


if __name__ == "__main__":
    main()
