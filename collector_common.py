"""
Shared serial data-collection helpers for the Gym Rep Counter.
"""

import argparse
import csv
import os
import sys
import time
from pathlib import Path

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("ERROR: pyserial is not installed. Run: pip install -r requirements.txt")
    sys.exit(1)

try:
    import winsound

    def beep(freq: int = 880, duration_ms: int = 180) -> None:
        winsound.Beep(freq, duration_ms)
except ImportError:
    def beep(freq: int = 880, duration_ms: int = 180) -> None:
        print("\a", end="", flush=True)


DEFAULT_DURATION_SEC = 20
BAUD_RATE = 115200
DATASET_ROOT = Path(__file__).resolve().parent / "gym_dataset"


def detect_serial_port() -> str | None:
    """Return the most likely Arduino Nano 33 BLE serial port, if found."""
    ports = list(serial.tools.list_ports.comports())
    if not ports:
        return None

    for port in ports:
        desc = f"{port.description} {port.manufacturer or ''}".lower()
        if "arduino" in desc or "nano" in desc or "usb serial" in desc:
            return port.device

    if len(ports) == 1:
        return ports[0].device

    print("\nAvailable serial ports:")
    for idx, port in enumerate(ports, start=1):
        print(f"  {idx}. {port.device} - {port.description}")
    choice = input("Select port number (or press Enter for COM3): ").strip()
    if choice.isdigit() and 1 <= int(choice) <= len(ports):
        return ports[int(choice) - 1].device
    return "COM3"


def choose_split() -> str:
    """Prompt the user for train vs test split."""
    raw = input("Dataset split [train/test] (default: train): ").strip().lower()
    if raw in ("test", "t"):
        return "test"
    return "train"


def validate_csv(filepath: Path, expected_duration_s: int) -> tuple[bool, list[str]]:
    """Verify row count, timestamp monotonicity, and g-force range."""
    issues: list[str] = []
    timestamps: list[int] = []
    mags: list[float] = []

    with filepath.open("r", newline="", encoding="utf-8") as f:
        reader = csv.reader(f)
        header = next(reader, None)
        if header != ["timestamp", "ax", "ay", "az"]:
            issues.append(f"Unexpected header: {header}")
            return False, issues

        for row_num, row in enumerate(reader, start=2):
            if len(row) != 4:
                issues.append(f"Malformed row {row_num}: {row}")
                continue
            try:
                ts = int(row[0])
                ax, ay, az = float(row[1]), float(row[2]), float(row[3])
            except ValueError:
                issues.append(f"Non-numeric value at row {row_num}: {row}")
                continue

            if timestamps and ts <= timestamps[-1]:
                issues.append(f"Non-increasing timestamp at row {row_num}: {ts}")
            timestamps.append(ts)
            mags.append((ax * ax + ay * ay + az * az) ** 0.5)

    row_count = len(timestamps)
    min_expected = int(expected_duration_s * 100 * 0.75)
    if row_count < min_expected:
        issues.append(
            f"Too few samples ({row_count} rows; expected ~{expected_duration_s * 100} at 100 Hz)."
        )

    if mags:
        max_mag = max(mags)
        min_mag = min(mags)
        if max_mag > 6.0:
            issues.append(
                f"Acceleration magnitude reached {max_mag:.2f} (check units; expected g around 1.0)."
            )
        if max_mag - min_mag < 0.01:
            issues.append("Sensor values barely changed (is the watch strapped and moving?).")

    return len(issues) == 0, issues


def record_session(port: str, label: str, split: str, duration_s: int) -> None:
    """Connect to the Arduino over Serial, count down, record CSV, and validate it."""
    out_dir = DATASET_ROOT / split / label
    out_dir.mkdir(parents=True, exist_ok=True)
    filename = out_dir / f"{label}.{int(time.time())}.csv"

    print(f"\nConnecting to {port} at {BAUD_RATE} baud...")
    with serial.Serial(port, BAUD_RATE, timeout=1) as ser:
        time.sleep(2.0)
        ser.reset_input_buffer()

        print(f"\n>>> Get ready for: {label} ({split})")
        print(">>> Keep wrist still for the first 1-2s after GO, then perform clean full reps.")
        for sec in (3, 2, 1):
            print(f"    {sec}...")
            beep(660, 140)
            time.sleep(0.86)

        print(f">>> RECORDING {label} for {duration_s}s — GO!")
        beep(1046, 300)
        ser.reset_input_buffer()

        with filename.open("w", newline="", encoding="utf-8") as f:
            writer = csv.writer(f)
            writer.writerow(["timestamp", "ax", "ay", "az"])

            start_ms = int(time.time() * 1000)
            last_sample_ms = -10

            while True:
                elapsed_ms = int(time.time() * 1000) - start_ms
                if elapsed_ms >= duration_s * 1000:
                    break

                raw_line = ser.readline().decode("utf-8", errors="ignore").strip()
                if raw_line.count(",") != 2:
                    continue

                parts = raw_line.split(",")
                try:
                    ax = float(parts[0])
                    ay = float(parts[1])
                    az = float(parts[2])
                except ValueError:
                    continue

                now_ms = int(time.time() * 1000) - start_ms
                if now_ms - last_sample_ms >= 9:
                    writer.writerow([now_ms, f"{ax:.4f}", f"{ay:.4f}", f"{az:.4f}"])
                    last_sample_ms = now_ms

    beep(523, 250)
    print(f"\n>>> DONE. Saved: {filename}")

    ok, issues = validate_csv(filename, duration_s)
    if ok:
        print(">>> CHECK: GOOD — Ready for Edge Impulse upload.")
    else:
        print(">>> CHECK: BAD — Issues detected:")
        for issue in issues:
            print(f"    - {issue}")
        ans = input("Delete this file and redo? [y/N]: ").strip().lower()
        if ans == "y":
            os.remove(filename)
            print("Deleted.")


def run_exercise_collector(label: str, description: str) -> None:
    """CLI entry point for a single-exercise collector script."""
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument(
        "--port",
        default=None,
        help="Serial port (e.g. COM3 on Windows). Auto-detected if omitted.",
    )
    parser.add_argument(
        "--split",
        choices=["train", "test"],
        default=None,
        help="Target dataset split (train or test).",
    )
    parser.add_argument(
        "--duration",
        type=int,
        default=DEFAULT_DURATION_SEC,
        help=f"Recording duration in seconds (default: {DEFAULT_DURATION_SEC}).",
    )
    args = parser.parse_args()

    port = args.port or detect_serial_port()
    if not port:
        print("ERROR: No serial ports found. Plug in your Arduino Nano 33 BLE Sense and retry.")
        sys.exit(1)

    print(f"=== {label} Data Collector ===")
    print(f"Port: {port} | Duration: {args.duration}s per file")

    while True:
        split = args.split or choose_split()
        input(f"Press ENTER to start 3-2-1 countdown for {label} ({split})...")
        record_session(port, label, split, args.duration)

        again = input(f"\nRecord another {label} file? [Y/n]: ").strip().lower()
        if again == "n":
            break
