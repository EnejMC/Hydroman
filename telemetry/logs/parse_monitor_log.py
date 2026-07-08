"""
parse_monitor_log.py — turn a pasted monitor.py terminal scrollback into a CSV
of unique readings (voltages, currents, power, temps, pressure), timestamped.

The terminal redraws the whole screen every ~0.1s but a new *packet* only
arrives every second or so (see "Packets rx: N  Last: X.X s ago"). This
script dedupes consecutive redraws of the same packet and reconstructs
elapsed time between packets from the "Last: X.X s ago" field, since the
log itself carries no wall-clock timestamp. Watchdog/reset-cause/link-retry
data is intentionally ignored.

Usage:
    python parse_monitor_log.py raw_log.txt out.csv
"""

import csv
import re
import sys

FIELD_PATTERNS = {
    "vac_V":      r"VAC\s+\(input voltage\)\s+([\d.]+)\s+V",
    "iac_mA":     r"IAC\s+\(input current\)\s+(\d+)\s+mA",
    "pac_W":      r"PAC\s+\(Cell power\)\s+(\d+)\s+W",
    "vbat_V":     r"VBAT\s+\(capacitor voltage\)\s+([\d.]+)\s+V",
    "ibat_mA":    r"IBAT\s+\(battery/cap current\)\s+(\d+)\s+mA",
    "pbat_W":     r"PBAT\s+\(Cap power\)\s+(\d+)\s+W",
    "iset_mA":    r"ISET\s+\(input current setpoint\)\s+(\d+)\s+mA",
    "temp_C":     r"TEMP\s+\(MLX90614 object\)\s+([\d.]+)\s+degC",
    "press_mbar": r"PRESS H2\s+(\d+)\s+mbar",
    "fan1_pct":   r"FAN1 duty\s+(\d+)\s+%",
    "tmotor_C":   r"TMOTOR\s+([\d.]+)\s+degC",
}
PACKET_PATTERN = r"Packets rx:\s+(\d+)\s+Last:\s+([\d.]+)\s+s ago"


def parse(text):
    field_matches = {k: [m.group(1) for m in re.finditer(p, text)] for k, p in FIELD_PATTERNS.items()}
    packets = [(int(m.group(1)), float(m.group(2))) for m in re.finditer(PACKET_PATTERN, text)]

    n = len(packets)
    for k, vals in field_matches.items():
        if len(vals) != n:
            raise ValueError(f"field {k} has {len(vals)} matches, expected {n} (malformed/truncated log?)")

    blocks = []
    for i in range(n):
        block = {k: float(field_matches[k][i]) for k in FIELD_PATTERNS}
        block["packet_id"], block["last_s"] = packets[i]
        blocks.append(block)

    # Dedupe consecutive redraws of the same packet_id, keep first occurrence's
    # readings, and use the final "last_s" seen for a packet as the elapsed
    # time until the next packet arrived.
    rows = []
    t = 0.0
    i = 0
    while i < len(blocks):
        pid = blocks[i]["packet_id"]
        run_start = blocks[i]
        j = i
        while j < len(blocks) and blocks[j]["packet_id"] == pid:
            j += 1
        run_end_last_s = blocks[j - 1]["last_s"]

        row = {"packet_id": pid, "t_s": round(t, 1)}
        row.update({k: run_start[k] for k in FIELD_PATTERNS})
        rows.append(row)

        t += run_end_last_s
        i = j

    return rows


def main():
    if len(sys.argv) != 3:
        raise SystemExit("Usage: python parse_monitor_log.py raw_log.txt out.csv")
    in_path, out_path = sys.argv[1], sys.argv[2]

    with open(in_path, encoding="utf-8", errors="replace") as f:
        text = f.read()

    rows = parse(text)
    if not rows:
        raise SystemExit("No packets found in log.")

    fieldnames = ["packet_id", "t_s"] + list(FIELD_PATTERNS)
    with open(out_path, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)

    print(f"Wrote {len(rows)} unique readings to {out_path}")


if __name__ == "__main__":
    main()
