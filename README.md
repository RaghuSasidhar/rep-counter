# Gym Rep Counter — Training Data Collection

Data-collection setup for **Arduino Nano 33 BLE Sense (Rev2)** + **Edge Impulse**, with a dedicated script per exercise:
- [collect_bicep_curl.py](collect_bicep_curl.py) -> `bicep_curl`
- [collect_chest_barbell_curl.py](collect_chest_barbell_curl.py) -> `chest_barbell_curl`
- [collect_lateral_pull.py](collect_lateral_pull.py) -> `lateral_pull`
- [collect_idle.py](collect_idle.py) -> `idle` (standing still, walking, resting, scrolling phone, drinking water)

## 1. Hardware Placement (v1 Collection Setup)
- Strap the **Arduino Nano 33 BLE Sense** tightly onto the top of your **left wrist** (watch face up).
- Point the **USB port toward your elbow** so the cable stays out of the way.
- Keep the USB cable loose to your laptop on the bench.

## 2. Upload the Arduino Sketch
1. Open `arduino_data_collector/arduino_data_collector.ino` in **Arduino IDE 2.x**.
2. Install **Arduino Mbed OS Nano Boards** in Board Manager and select **Arduino Nano 33 BLE Sense**.
3. Install `Arduino_BMI270_BMM150` in Library Manager (if using Rev1, comment out `#define USE_REV2_BMI270` and install `Arduino_LSM9DS1`).
4. Upload the sketch.

## 3. Install Python Dependencies
```powershell
pip install -r requirements.txt
```

## 4. Collect Training Data
Run the script for the exercise you are performing:
```powershell
python collect_bicep_curl.py
python collect_chest_barbell_curl.py
python collect_lateral_pull.py
python collect_idle.py
```

Optional flags (work on every script):
- `--port COM4` (if auto-detection picks the wrong port)
- `--split test` (keep ~20% of files in `gym_dataset/test/<exercise>/` for Edge Impulse model testing)
- `--duration 20` (default is 20 seconds per file at ~100 Hz)

### Recommended Dataset Size
- `bicep_curl`: 12–15 files (20s each)
- `chest_barbell_curl`: 12–15 files (20s each)
- `lateral_pull`: 12–15 files (20s each)
- `idle`: 15–20 files (20s each, mixing standing, walking, sitting, drinking water)

## 5. Upload to Edge Impulse
Each script saves CSVs into `gym_dataset/train/<exercise>/` or `gym_dataset/test/<exercise>/`.
Upload them in **Edge Impulse -> Data acquisition -> Upload data**, matching each label (`bicep_curl`, `chest_barbell_curl`, `lateral_pull`, `idle`).
