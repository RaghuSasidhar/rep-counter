/*
 * Gym Rep Counter - BLE + IMU 100 Hz Test Sketch
 * Board: Arduino Nano 33 BLE Rev1 (LSM9DS1 IMU)
 *
 * Libraries required (Arduino IDE -> Library Manager):
 *   - Arduino_LSM9DS1  (uncomment USE_REV2_BMI270 below if using Rev2)
 *   - ArduinoBLE
 *
 * Built-in LED status:
 *   - Fast blink (150 ms) : IMU or BLE failed to start
 *   - Slow blink (500 ms) : Ready & advertising as "GymWatch"
 *   - Solid ON            : Connected over BLE
 *
 * Works standalone on a power bank (does NOT wait for Serial Monitor).
 */

// #define USE_REV2_BMI270

#ifdef USE_REV2_BMI270
  #include <Arduino_BMI270_BMM150.h>
#else
  #include <Arduino_LSM9DS1.h>
#endif
#include <ArduinoBLE.h>

// Custom BLE service & data characteristic
BLEService gymService("19B10000-E8F2-537E-4F6C-D104768A1214");
BLECharacteristic imuChar(
  "19B10001-E8F2-537E-4F6C-D104768A1214",
  BLERead | BLENotify,
  80  // 5 samples x 16 bytes (uint32_t t_ms + 3 floats)
);

// Exact 100 Hz timing (10,000 us per sample)
const unsigned long SAMPLE_INTERVAL_US = 10000UL;
const int BATCH_SIZE = 5;  // 5 samples per BLE packet -> 20 packets/sec = 100 Hz

struct __attribute__((packed)) ImuSample {
  uint32_t t_ms;
  float ax;
  float ay;
  float az;
};

ImuSample batch[BATCH_SIZE];
int batchIndex = 0;

unsigned long nextSampleUs = 0;
unsigned long lastRatePrintMs = 0;
unsigned long lastLedBlinkMs = 0;
unsigned long sampleCountInSec = 0;
bool ledState = false;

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
  // Do NOT use "while (!Serial);" so the board runs on a power bank too.
  unsigned long waitStart = millis();
  while (!Serial && (millis() - waitStart < 1500)) {
    ;
  }

  if (!IMU.begin()) {
    Serial.println("ERROR: IMU failed to initialize!");
    blinkError();
  }

  if (!BLE.begin()) {
    Serial.println("ERROR: BLE failed to initialize!");
    blinkError();
  }

  BLE.setLocalName("GymWatch");
  BLE.setDeviceName("GymWatch");
  BLE.setAdvertisedService(gymService);
  gymService.addCharacteristic(imuChar);
  BLE.addService(gymService);
  BLE.advertise();

  Serial.println("GymWatch BLE + IMU Test READY");
  Serial.println("Advertising over BLE as 'GymWatch'...");
  Serial.println("Sampling locked at 100 Hz (5 samples/packet, 20 packets/sec).");

  nextSampleUs = micros();
  lastRatePrintMs = millis();
}

void loop() {
  BLE.poll();

  BLEDevice central = BLE.central();
  bool connected = central && central.connected();

  // LED feedback: solid ON when connected, slow blink while advertising
  if (connected) {
    digitalWrite(LED_BUILTIN, HIGH);
  } else {
    if (millis() - lastLedBlinkMs >= 500) {
      lastLedBlinkMs = millis();
      ledState = !ledState;
      digitalWrite(LED_BUILTIN, ledState ? HIGH : LOW);
    }
  }

  // Non-blocking hardware-timed 100 Hz sampling
  unsigned long nowUs = micros();
  if ((long)(nowUs - nextSampleUs) >= 0) {
    nextSampleUs += SAMPLE_INTERVAL_US;
    // Catch up cleanly if loop was ever delayed
    if ((long)(nowUs - nextSampleUs) > 50000L) {
      nextSampleUs = nowUs + SAMPLE_INTERVAL_US;
    }

    float ax = 0, ay = 0, az = 0;
    if (IMU.accelerationAvailable()) {
      IMU.readAcceleration(ax, ay, az);
    }

    uint32_t t_ms = millis();
    batch[batchIndex].t_ms = t_ms;
    batch[batchIndex].ax = ax;
    batch[batchIndex].ay = ay;
    batch[batchIndex].az = az;
    batchIndex++;
    sampleCountInSec++;

    if (batchIndex >= BATCH_SIZE) {
      if (connected && imuChar.subscribed()) {
        imuChar.writeValue((uint8_t*)batch, sizeof(batch));
      }
      batchIndex = 0;
    }

    // Print live rate check once per second when USB Serial is open
    if (Serial && (t_ms - lastRatePrintMs >= 1000)) {
      Serial.print("Rate: ");
      Serial.print(sampleCountInSec);
      Serial.print(" Hz | BLE: ");
      Serial.print(connected ? "CONNECTED" : "advertising");
      Serial.print(" | ax,ay,az: ");
      Serial.print(ax, 3);
      Serial.print(", ");
      Serial.print(ay, 3);
      Serial.print(", ");
      Serial.println(az, 3);
      sampleCountInSec = 0;
      lastRatePrintMs = t_ms;
    }
  }
}
