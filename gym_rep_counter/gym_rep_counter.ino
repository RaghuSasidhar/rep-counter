/*
 * Gym Rep Counter - On-Device Inference + BLE Sketch
 * Board: Arduino Nano 33 BLE Rev1 (LSM9DS1 IMU)
 *
 * Libraries required:
 *   1. RaghuSasidhar-project-1_inferencing  (from your Edge Impulse .zip export)
 *   2. Arduino_LSM9DS1                      (uncomment USE_REV2_BMI270 if using Rev2)
 *   3. ArduinoBLE
 *
 * Works both on USB Serial (115200 baud) and standalone on a power bank/battery.
 */

// #define USE_REV2_BMI270

#ifdef USE_REV2_BMI270
  #include <Arduino_BMI270_BMM150.h>
#else
  #include <Arduino_LSM9DS1.h>
#endif
#include <ArduinoBLE.h>
#include <RaghuSasidhar-project-1_inferencing.h>

// BLE Service & Characteristics
BLEService repService("19B10010-E8F2-537E-4F6C-D104768A1214");
BLEIntCharacteristic totalRepChar("19B10011-E8F2-537E-4F6C-D104768A1214", BLERead | BLENotify);
BLEStringCharacteristic statusChar("19B10012-E8F2-537E-4F6C-D104768A1214", BLERead | BLENotify, 40);

// Inference & rep-counting parameters
static const float CONFIDENCE_THRESHOLD = 0.60f;
static const unsigned long REP_DEBOUNCE_MS = 800UL;
static const int SAMPLES_PER_INFERENCE = 20; // 200 ms @ 100 Hz

static float buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE] = { 0 };
static unsigned long nextSampleUs = 0;
static int totalSamplesCollected = 0;
static int samplesSinceLastInference = 0;

// State tracking for transition-based rep counting
static String activeExercise = "idle";
static unsigned long lastRepTimeMs = 0;
static int totalReps = 0;

static bool ei_get_data_ready = false;

static int get_signal_data(size_t offset, size_t length, float *out_ptr) {
  memcpy(out_ptr, buffer + offset, length * sizeof(float));
  return 0;
}

void blinkError() {
  pinMode(LED_BUILTIN, OUTPUT);
  while (1) {
    digitalWrite(LED_BUILTIN, HIGH);
    delay(150);
    digitalWrite(LED_BUILTIN, LOW);
    delay(150);
  }
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  Serial.begin(115200);
  unsigned long waitStart = millis();
  while (!Serial && (millis() - waitStart < 1500)) {
    ;
  }

  if (!IMU.begin()) {
    Serial.println("ERROR: Failed to initialize IMU!");
    blinkError();
  }

  if (!BLE.begin()) {
    Serial.println("ERROR: Failed to initialize BLE!");
    blinkError();
  }

  BLE.setLocalName("GymWatch");
  BLE.setDeviceName("GymWatch");
  BLE.setAdvertisedService(repService);
  repService.addCharacteristic(totalRepChar);
  repService.addCharacteristic(statusChar);
  BLE.addService(repService);
  totalRepChar.writeValue(0);
  statusChar.writeValue("idle:0");
  BLE.advertise();

  Serial.println("GymWatch Rep Counter READY!");
  Serial.println("Filling initial 2-second window...");

  nextSampleUs = micros();
}

void loop() {
  BLE.poll();

  // Sample IMU at locked 100 Hz (EI_CLASSIFIER_INTERVAL_MS = 10 ms)
  unsigned long nowUs = micros();
  if ((long)(nowUs - nextSampleUs) >= 0) {
    nextSampleUs += (unsigned long)EI_CLASSIFIER_INTERVAL_MS * 1000UL;
    if ((long)(nowUs - nextSampleUs) > 50000L) {
      nextSampleUs = nowUs + (unsigned long)EI_CLASSIFIER_INTERVAL_MS * 1000UL;
    }

    float ax = 0, ay = 0, az = 0;
    if (IMU.accelerationAvailable()) {
      IMU.readAcceleration(ax, ay, az);
    }

    // Shift sliding window left by 3 axes and append newest reading
    numpy::roll(buffer, EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE, -EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME);
    buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 3] = ax;
    buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 2] = ay;
    buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 1] = az;

    if (totalSamplesCollected < EI_CLASSIFIER_RAW_SAMPLE_COUNT) {
      totalSamplesCollected++;
    } else {
      ei_get_data_ready = true;
      samplesSinceLastInference++;
    }
  }

  // Run Edge Impulse inference every 200 ms (20 new samples)
  if (ei_get_data_ready && samplesSinceLastInference >= SAMPLES_PER_INFERENCE) {
    samplesSinceLastInference = 0;

    signal_t signal;
    signal.total_length = EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE;
    signal.get_data = &get_signal_data;

    ei_impulse_result_t result = { 0 };
    EI_IMPULSE_ERROR err = run_classifier(&signal, &result, false);
    if (err != EI_IMPULSE_OK) {
      Serial.print("Classifier error: ");
      Serial.println(err);
      return;
    }

    // Find top predicted class
    String bestLabel = "idle";
    float bestScore = 0.0f;
    for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
      if (result.classification[ix].value > bestScore) {
        bestScore = result.classification[ix].value;
        bestLabel = String(result.classification[ix].label);
      }
    }

    // Count a rep on transition from "idle" -> exercise with >= 60% confidence
    unsigned long nowMs = millis();
    if (bestScore >= CONFIDENCE_THRESHOLD) {
      if (bestLabel != "idle" && activeExercise == "idle" && (nowMs - lastRepTimeMs > REP_DEBOUNCE_MS)) {
        totalReps++;
        lastRepTimeMs = nowMs;
        activeExercise = bestLabel;

        // Visual flash on built-in LED + BLE notify
        digitalWrite(LED_BUILTIN, HIGH);
        totalRepChar.writeValue(totalReps);
        statusChar.writeValue(bestLabel + ":" + String(totalReps));

        Serial.print(">>> REP #");
        Serial.print(totalReps);
        Serial.print(" [");
        Serial.print(bestLabel);
        Serial.print("] (");
        Serial.print(bestScore * 100.0f, 1);
        Serial.println("%)");
      } else if (bestLabel == "idle") {
        activeExercise = "idle";
        digitalWrite(LED_BUILTIN, LOW);
      }
    }

    // Print live classification summary
    Serial.print("Pred: ");
    Serial.print(bestLabel);
    Serial.print(" (");
    Serial.print(bestScore * 100.0f, 0);
    Serial.print("%) | Total Reps: ");
    Serial.println(totalReps);
  }
}
