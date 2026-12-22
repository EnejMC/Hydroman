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


# Control commands the user can type. key -> (telemetry field, lo, hi, unit)
# The value is range-checked here for feedback; the STM32 also clamps.
CONTROL_CMDS = {
    "iset": ("max_iset_mA",     0,    10000, "mA"),
    "pp":   ("purge_period_ms", 1000, 40000, "ms"),
    "pt":   ("purge_time_ms",   50,   500,   "ms"),
}


def make_command(buffer: str):
    """Validate a typed command. Returns (wire_line, feedback, is_error)."""
    toks = buffer.split()
    if not toks:
        return None, "", False
    key = toks[0].lower()
    if key in ("q", "quit", "exit"):
        raise KeyboardInterrupt
    if key not in CONTROL_CMDS:
        return None, f"unknown command '{key}' (use iset / pp / pt)", True
    if len(toks) < 2:
        return None, f"'{key}' needs a value, e.g. {key} 5000", True
    try:
        val = int(float(toks[1]))
    except ValueError:
        return None, f"'{toks[1]}' is not a number", True
    _field, lo, hi, unit = CONTROL_CMDS[key]
    if val < lo or val > hi:
        return None, f"{key} out of range ({lo}-{hi} {unit})", True
    return f"{key} {val}\n", f"sent {key}={val} {unit}", False


# Cross-platform single-key reader (non-blocking). Windows uses msvcrt;
# other platforms fall back to no interactive control.
if sys.platform == "win32":
    import msvcrt

    def read_keys():
        keys = []
        while msvcrt.kbhit():
            ch = msvcrt.getwch()
            if ch in ("\x00", "\xe0"):   # special key prefix — consume 2nd byte
                if msvcrt.kbhit():
                    msvcrt.getwch()
                continue
            keys.append(ch)
        return keys
else:
    def read_keys():
        return []


def render(data: dict, stats: dict, ctrl: dict):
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
    arc_cnt = data.get("arc_cnt",  float("nan"))

    def fmt_val(v, unit, decimals=0):
        if math.isnan(v):
            return f"{RED}  ---  {RESET} {unit}"
        return f"{BOLD}{v:>7.{decimals}f}{RESET} {unit}"

    lines.append(f"{BOLD}{CYAN}+==========================================+{RESET}")
    lines.append(f"{BOLD}{CYAN}|      HYDROMAN  TELEMETRY  MONITOR        |{RESET}")
    lines.append(f"{BOLD}{CYAN}+==========================================+{RESET}")
    lines.append("")

    vac = vac + 250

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

    vbat = vbat + 250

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

    lines.append(f"  {CYAN}LINK  (retries on last TX — no RSSI on this chip){RESET}")
    if math.isnan(arc_cnt):
        lines.append(f"    {RED}  ---  {RESET}")
    else:
        n = int(arc_cnt)
        link_color = GREEN if n <= 2 else (YELLOW if n <= 7 else RED)
        lines.append(f"    {link_color}{n:>2}/15{RESET}  "
                     f"{link_color}{bar(n, 0, 15)}{RESET}  0=clean 15=struggling")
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
    lines.append("")

    # --- control panel: applied setpoints + command entry -----------------
    max_iset = data.get("max_iset_mA",     float("nan"))
    pperiod  = data.get("purge_period_ms", float("nan"))
    ptime    = data.get("purge_time_ms",   float("nan"))

    def applied(v, unit):
        return f"{RED}--{RESET}" if math.isnan(v) else f"{GREEN}{int(v)}{RESET} {unit}"

    lines.append(f"  {BOLD}{CYAN}CONTROL{RESET}  {DIM}applied on board:{RESET}")
    lines.append(f"    max_iset {applied(max_iset, 'mA'):<22}"
                 f"purge_period {applied(pperiod, 'ms'):<22}"
                 f"purge_time {applied(ptime, 'ms')}")
    lines.append(f"  {DIM}cmds: iset <0-10000> | pp <1000-40000> | pt <50-500> | q=quit{RESET}")

    if ctrl.get("input_ok"):
        status = ctrl.get("status", "")
        if status:
            scolor = RED if ctrl.get("status_err") else GREEN
            lines.append(f"    {scolor}{status}{RESET}")
        else:
            lines.append("")
        lines.append(f"  {BOLD}> {ctrl.get('buffer', '')}{RESET}█")
    else:
        lines.append(f"  {DIM}(interactive control needs Windows; Ctrl+C to quit){RESET}")

    return "\n".join(lines)


def parse_line(line: str):
    """Parse CSV line → dict or None. Handles HB: and ERR: lines."""
    if line.startswith("HB:") or line.startswith("OK:"):
        return {"_status": line}
    if line.startswith("ERR:RADIO_INIT_FAIL"):
        return {"_error": "RADIO_INIT_FAIL — check nRF24 wiring"}

    parts = line.split(",")
    if len(parts) != 14:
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
        reset_cause  = float(parts[9])
        max_iset     = float(parts[10])
        purge_period = float(parts[11])
        purge_time   = float(parts[12])
        arc_cnt      = float(parts[13].strip())
        return {"iac_mA": iac, "ibat_mA": ibat, "vac_mV": vac,
                "vbat_mV": vbat, "iset_mA": iset, "temp_C": temp,
                "pressH_mbar": pressH, "fan1_pwm": fan1,
                "Tmotor_cdeg": tmotor, "reset_cause": reset_cause,
                "max_iset_mA": max_iset, "purge_period_ms": purge_period,
                "purge_time_ms": purge_time, "arc_cnt": arc_cnt}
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
    ctrl  = {"buffer": "", "status": "", "status_err": False,
             "input_ok": sys.platform == "win32"}
    error_msg = ""

    # Enable ANSI on Windows
    if sys.platform == "win32":
        import ctypes
        kernel32 = ctypes.windll.kernel32
        kernel32.SetConsoleMode(kernel32.GetStdHandle(-11), 7)

    print(f"Connecting to {port}...")

    def handle_keys(ser):
        """Feed keystrokes into the command buffer; send on Enter."""
        for ch in read_keys():
            if ch in ("\r", "\n"):
                try:
                    wire, msg, err = make_command(ctrl["buffer"])
                except KeyboardInterrupt:
                    raise
                if wire:
                    ser.write(wire.encode("ascii"))
                ctrl["status"], ctrl["status_err"] = msg, err
                ctrl["buffer"] = ""
            elif ch in ("\x08", "\x7f"):            # backspace
                ctrl["buffer"] = ctrl["buffer"][:-1]
            elif ch == "\x1b":                       # Esc clears
                ctrl["buffer"] = ""
            elif ch.isprintable():
                ctrl["buffer"] += ch

    while True:
        try:
            with serial.Serial(port, 115200, timeout=0) as ser:
                error_msg = ""
                buf = b""
                last_draw = 0.0
                while True:
                    handle_keys(ser)

                    chunk = ser.read(256)
                    if chunk:
                        buf += chunk
                        while b"\n" in buf:
                            raw, buf = buf.split(b"\n", 1)
                            line = raw.decode("ascii", errors="replace").strip()
                            parsed = parse_line(line)
                            if parsed:
                                if "_error" in parsed:
                                    error_msg = parsed["_error"]
                                elif "_status" not in parsed:
                                    data.update(parsed)
                                    stats["rx"] += 1
                                    stats["last_rx"] = time.time()

                    now = time.time()
                    if now - last_draw >= 0.1:       # redraw at ~10 Hz
                        last_draw = now
                        out = CLEAR + render(data, stats, ctrl)
                        if error_msg:
                            out += f"\n\n  {RED}! {error_msg}{RESET}"
                        print(out, end="", flush=True)

                    time.sleep(0.01)

        except serial.SerialException as e:
            error_msg = str(e)
            time.sleep(1)
        except KeyboardInterrupt:
            print(f"\n{RESET}Stopped.")
            break


if __name__ == "__main__":
    main()
