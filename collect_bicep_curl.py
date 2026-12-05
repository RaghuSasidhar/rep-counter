"""Collect training/test accelerometer data for Bicep Curls."""

from collector_common import run_exercise_collector

if __name__ == "__main__":
    run_exercise_collector(
        label="bicep_curl",
        description="Collect wrist accelerometer CSV data for bicep curls.",
    )
