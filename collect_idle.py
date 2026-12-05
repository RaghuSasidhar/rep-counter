"""Collect training/test accelerometer data for Idle / Rest states."""

from collector_common import run_exercise_collector

if __name__ == "__main__":
    run_exercise_collector(
        label="idle",
        description="Collect wrist accelerometer CSV data for idle/rest states.",
    )
