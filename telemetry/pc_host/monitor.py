"""
monitor.py — live terminal display of Hydroman telemetry

Reads the Pico WH USB-CDC serial port and shows all 8 channels
updating in place. No openDAQ needed — pure pyserial.

Usage:
    python monitor.py           # auto-detect Pico (VID 0x2E8A)
    python monitor.py COM5      # explicit port
    python monitor.py /dev/ttyACM0
"""

import sys
import io
import time
import math
import serial
import serial.tools.list_ports

# Force UTF-8 output on Windows so block/box chars don't crash
if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

# ANSI helpers (work on Windows 10+, Linux, macOS)
CLEAR  = "\033[2J\033[H"
BOLD   = "\033[1m"
DIM    = "\033[2m"
RED    = "\033[31m"
GREEN  = "\033[32m"
YELLOW = "\033[33m"
CYAN   = "\033[36m"
RESET  = "\033[0m"


def find_pico_port():
    for p in serial.tools.list_ports.comports():
        if p.vid == 0x2E8A:
            return p.device
    return None


def bar(value, lo, hi, width=20):
    """ASCII progress bar. Returns empty string if value is NaN."""
    if math.isnan(value):
        return "[" + "?" * width + "]"
    frac = max(0.0, min(1.0, (value - lo) / (hi - lo)))
    filled = int(frac * width)
    return "[" + "#" * filled + "-" * (width - filled) + "]"


# Reset-cause bitmask — must match RSTF_* in Core/Src/main.c
RESET_FLAGS = [
    (0x01, "IWDG watchdog reset"),   # firmware hung — the one to watch for
    (0x02, "WWDG watchdog reset"),
    (0x04, "Software reset"),
    (0x08, "NRST pin reset"),
    (0x10, "Power-on / brown-out"),
    (0x20, "Low-power / option-byte"),
]


def decode_reset_cause(code):
    """Turn the reset-cause bitmask into readable names.
    Returns (list_of_names, is_watchdog)."""
    code = int(code)
    names = [name for bit, name in RESET_FLAGS if code & bit]
    if not names:
        names = ["(none reported)"] if code == 0 else [f"unknown 0x{code:02X}"]
    return names, bool(code & 0x01)


def render(data: dict, stats: dict):
    """Render the full dashboard to a string (printed all at once to avoid flicker)."""
    lines = []

    iac    = data.get("iac_mA",    float("nan"))
    ibat   = data.get("ibat_mA",   float("nan"))
    vac    = data.get("vac_mV",    float("nan"))
    vbat   = data.get("vbat_mV",   float("nan"))
    iset   = data.get("iset_mA",   float("nan"))
    temp   = data.get("temp_C",    float("nan"))
    pressH = data.get("pressH_mbar",  float("nan"))
    fan1   = data.get("fan1_pwm",     float("nan"))
    tmotor = data.get("Tmotor_cdeg",  float("nan"))
    reset_cause = data.get("reset_cause",  float("nan"))

    def fmt_val(v, unit, decimals=0):
        if math.isnan(v):
            return f"{RED}  ---  {RESET} {unit}"
        return f"{BOLD}{v:>7.{decimals}f}{RESET} {unit}"

    lines.append(f"{BOLD}{CYAN}+==========================================+{RESET}")
    lines.append(f"{BOLD}{CYAN}|      HYDROMAN  TELEMETRY  MONITOR        |{RESET}")
    lines.append(f"{BOLD}{CYAN}+==========================================+{RESET}")
    lines.append("")

    lines.append(f"  {CYAN}VAC  (input voltage){RESET}")
    lines.append(f"    {fmt_val(vac/1000 if not math.isnan(vac) else float('nan'), 'V', 2)}  "
                 f"{bar(vac, 4000, 15000)}  4-15 V")
    lines.append("")

    lines.append(f"  {CYAN}IAC  (input current){RESET}")
    lines.append(f"    {fmt_val(iac, 'mA')}  "
                 f"{bar(iac, 0, 6000)}  0-6 A")
    lines.append("")

    PowerCell = (vac/1000) * (iac/1000)

    lines.append(f"  {CYAN}PAC  (Cell power){RESET}")
    lines.append(f"    {fmt_val(PowerCell, 'W')}  "
                 f"{bar(PowerCell, 0, 45)}  0-45 W")
    lines.append("")

    lines.append(f"  {CYAN}VBAT (capacitor voltage){RESET}")
    lines.append(f"    {fmt_val(vbat/1000 if not math.isnan(vbat) else float('nan'), 'V', 2)}  "
                 f"{bar(vbat, 10000, 14000)}  10-14 V")
    lines.append("")

    lines.append(f"  {CYAN}IBAT (battery/cap current){RESET}")
    lines.append(f"    {fmt_val(ibat, 'mA')}  "
                 f"{bar(ibat, 0, 10000)}  0-10 A")
    lines.append("")

    PowerCap = (vbat/1000) * (ibat/1000)

    lines.append(f"  {CYAN}PBAT  (Cap power){RESET}")
    lines.append(f"    {fmt_val(PowerCap, 'W')}  "
                 f"{bar(PowerCap, 0, 45)}  0-45 W")
    lines.append("")

    lines.append(f"  {CYAN}ISET (input current setpoint){RESET}")
    lines.append(f"    {fmt_val(iset, 'mA')}  "
                 f"{bar(iset, 0, 3000)}  0-3 A")
    lines.append("")

    temp_color = RED if (not math.isnan(temp) and temp > 60) else RESET
    lines.append(f"  {CYAN}TEMP (MLX90614 object){RESET}")
    lines.append(f"    {temp_color}{fmt_val(temp, 'degC', 1)}{RESET}  "
                 f"{bar(temp, 0, 80)}  0-80 degC {RED}lim 60{RESET}")
    lines.append("")

    pressH_color = RED if (not math.isnan(pressH) and pressH > 600) else RESET
    lines.append(f"  {CYAN}PRESS H2{RESET}")
    lines.append(f"    {pressH_color}{fmt_val(pressH, 'mbar')}{RESET}  "
                 f"{bar(pressH, 0, 700)}  0-700 mbar  {RED}lim 600{RESET}")
    lines.append("")

    lines.append(f"  {CYAN}FAN1 duty{RESET}")
    lines.append(f"    {fmt_val(fan1, '%')}  "
                 f"{bar(fan1, 0, 100)}  0-100 %")
    lines.append("")

    tmotor_color = RED if (not math.isnan(tmotor) and tmotor > 120) else RESET
    lines.append(f"  {CYAN}TMOTOR{RESET}")
    lines.append(f"    {tmotor_color}{fmt_val(tmotor, 'degC', 1)}{RESET}  "
                 f"{bar(tmotor, 0, 150)}  0-150 degC  {RED}lim 120{RESET}")
    lines.append("")

    lines.append(f"  {CYAN}RESET CAUSE{RESET}")
    if math.isnan(reset_cause):
        lines.append(f"    {RED}  ---  {RESET}")
    else:
        names, is_wdt = decode_reset_cause(reset_cause)
        color = RED if is_wdt else GREEN
        lines.append(f"    {color}0x{int(reset_cause):02X}{RESET}  "
                     f"{color}{', '.join(names)}{RESET}")
    lines.append("")

    lines.append(f"  {DIM}{'-' * 42}{RESET}")

    age = time.time() - stats.get("last_rx", 0)
    age_str = f"{age:.1f} s ago" if stats.get("last_rx") else "waiting..."
    age_color = RED if age > 3 else GREEN
    lines.append(
        f"  {DIM}Packets rx: {stats.get('rx', 0):>5}   "
        f"Last: {age_color}{age_str}{RESET}  "
        f"{DIM}Port: {stats.get('port', '?')}{RESET}"
    )
    lines.append(f"  {DIM}Ctrl+C to quit{RESET}")

    return "\n".join(lines)


def parse_line(line: str):
    """Parse CSV line → dict or None. Handles HB: and ERR: lines."""
    if line.startswith("HB:") or line.startswith("OK:"):
        return {"_status": line}
    if line.startswith("ERR:RADIO_INIT_FAIL"):
        return {"_error": "RADIO_INIT_FAIL — check nRF24 wiring"}

    parts = line.split(",")
    if len(parts) != 10:
        return None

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
        reset_cause = float(parts[9].strip())
        return {"iac_mA": iac, "ibat_mA": ibat, "vac_mV": vac,
                "vbat_mV": vbat, "iset_mA": iset, "temp_C": temp,
                "pressH_mbar": pressH, "fan1_pwm": fan1,
                "Tmotor_cdeg": tmotor, "reset_cause": reset_cause}
    except ValueError:
        return None


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else find_pico_port()
    if port is None:
        print("ERROR: Pico not found. Available ports:")
        for p in serial.tools.list_ports.comports():
            print(f"  {p.device}: {p.description}")
        sys.exit(1)

    data  = {}
    stats = {"rx": 0, "last_rx": 0, "port": port}
    error_msg = ""

    # Enable ANSI on Windows
    if sys.platform == "win32":
        import ctypes
        kernel32 = ctypes.windll.kernel32
        kernel32.SetConsoleMode(kernel32.GetStdHandle(-11), 7)

    print(f"Connecting to {port}...")

    while True:
        try:
            with serial.Serial(port, 115200, timeout=0.5) as ser:
                error_msg = ""
                while True:
                    raw = ser.readline()
                    if raw:
                        line = raw.decode("ascii", errors="replace").strip()
                        parsed = parse_line(line)
                        if parsed:
                            if "_error" in parsed:
                                error_msg = parsed["_error"]
                            elif "_status" not in parsed:
                                data.update(parsed)
                                stats["rx"] += 1
                                stats["last_rx"] = time.time()

                    # Redraw every cycle (even on timeout, to update the age counter)
                    out = CLEAR + render(data, stats)
                    if error_msg:
                        out += f"\n\n  {RED}! {error_msg}{RESET}"
                    print(out, end="", flush=True)

        except serial.SerialException as e:
            error_msg = str(e)
            time.sleep(1)
        except KeyboardInterrupt:
            print(f"\n{RESET}Stopped.")
            break


if __name__ == "__main__":
    main()
