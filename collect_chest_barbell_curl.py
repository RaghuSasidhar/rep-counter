"""Collect training/test accelerometer data for Chest Barbell Curls."""

from collector_common import run_exercise_collector

if __name__ == "__main__":
    run_exercise_collector(
        label="chest_barbell_curl",
        description="Collect wrist accelerometer CSV data for chest barbell curls.",
    )
