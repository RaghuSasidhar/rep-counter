"""Collect training/test accelerometer data for Lateral Pulls."""

from collector_common import run_exercise_collector

if __name__ == "__main__":
    run_exercise_collector(
        label="lateral_pull",
        description="Collect wrist accelerometer CSV data for lateral pulls.",
    )
