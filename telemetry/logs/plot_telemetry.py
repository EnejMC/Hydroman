"""
plot_telemetry.py — plot a Hydroman telemetry CSV (see parse_monitor_log.py)

Usage:
    python plot_telemetry.py [path/to/file.csv]

If no path is given, the newest hydroman_telemetry_*.csv in this folder is used.
Produces one PNG next to the CSV and opens an interactive window.
"""

import sys
import csv
import glob
import os

import matplotlib.pyplot as plt

HERE = os.path.dirname(os.path.abspath(__file__))


def find_latest_csv():
    candidates = sorted(glob.glob(os.path.join(HERE, "hydroman_telemetry_*.csv")))
    if not candidates:
        raise SystemExit("No hydroman_telemetry_*.csv found next to this script.")
    return candidates[-1]


def load(path):
    rows = []
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            rows.append({k: float(v) for k, v in row.items()})
    return rows


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else find_latest_csv()
    rows = load(path)

    t = [r["t_s"] for r in rows]

    fig, axes = plt.subplots(5, 1, figsize=(10, 13), sharex=True)
    fig.suptitle(f"Hydroman telemetry — {os.path.basename(path)}")

    ax = axes[0]
    ax.plot(t, [r["vac_V"] for r in rows], "o-", label="VAC (input)")
    ax.plot(t, [r["vbat_V"] for r in rows], "o-", label="VBAT (capacitor)")
    ax.set_ylabel("Voltage (V)")
    ax.legend(loc="best")
    ax.grid(True, alpha=0.3)

    ax = axes[1]
    ax.plot(t, [r["iac_mA"] for r in rows], "o-", label="IAC (input)")
    ax.plot(t, [r["ibat_mA"] for r in rows], "o-", label="IBAT (cap/battery)")
    ax.plot(t, [r["iset_mA"] for r in rows], "--", label="ISET (setpoint)", color="gray")
    ax.set_ylabel("Current (mA)")
    ax.legend(loc="best")
    ax.grid(True, alpha=0.3)

    ax = axes[2]
    ax.plot(t, [r["pac_W"] for r in rows], "o-", label="PAC (cell power)")
    ax.plot(t, [r["pbat_W"] for r in rows], "o-", label="PBAT (cap power)")
    ax.set_ylabel("Power (W)")
    ax.legend(loc="best")
    ax.grid(True, alpha=0.3)

    ax = axes[3]
    ax.plot(t, [r["temp_C"] for r in rows], "o-", color="tab:red", label="TEMP (MLX90614)")
    ax.plot(t, [r["tmotor_C"] for r in rows], "o-", color="tab:orange", label="TMOTOR")
    ax.set_ylabel("Temperature (°C)")
    ax.legend(loc="best")
    ax.grid(True, alpha=0.3)

    ax = axes[4]
    ax.plot(t, [r["press_mbar"] for r in rows], "o-", color="tab:blue", label="PRESS H2")
    ax.set_ylabel("Pressure (mbar)")
    ax2 = ax.twinx()
    ax2.plot(t, [r["fan1_pct"] for r in rows], "o-", color="tab:green", alpha=0.6, label="FAN1 duty")
    ax2.set_ylabel("Fan duty (%)")
    lines1, labels1 = ax.get_legend_handles_labels()
    lines2, labels2 = ax2.get_legend_handles_labels()
    ax.legend(lines1 + lines2, labels1 + labels2, loc="best")
    ax.grid(True, alpha=0.3)
    ax.set_xlabel("Elapsed time (s)")

    fig.tight_layout()
    out_png = os.path.splitext(path)[0] + ".png"
    fig.savefig(out_png, dpi=150)
    print(f"Saved {out_png}")
    plt.show()


if __name__ == "__main__":
    main()
