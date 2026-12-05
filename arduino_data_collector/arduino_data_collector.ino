/*
 * Gym Rep Counter - Data Collection Sketch
 * Board: Arduino Nano 33 BLE Sense Rev2 (BMI270 IMU)
 *
 * Streams raw accelerometer data (ax, ay, az in g) at ~100 Hz over USB Serial
 * for Edge Impulse CSV collection via collect.py.
 *
 * Note: If you are using the older Rev1 board (LSM9DS1), comment out
 * #define USE_REV2_BMI270 below.
 */

#define USE_REV2_BMI270

#ifdef USE_REV2_BMI270
  #include <Arduino_BMI270_BMM150.h>
#else
  #include <Arduino_LSM9DS1.h>
#endif

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    ; // Wait for USB serial connection
  }

  if (!IMU.begin()) {
    // Blink built-in LED rapidly if IMU fails to initialize
    pinMode(LED_BUILTIN, OUTPUT);
    while (1) {
      digitalWrite(LED_BUILTIN, HIGH);
      delay(150);
      digitalWrite(LED_BUILTIN, LOW);
      delay(150);
    }
  }
}

void loop() {
  float ax, ay, az;

  if (IMU.accelerationAvailable()) {
    IMU.readAcceleration(ax, ay, az);
    // Output ONLY "ax,ay,az" in g (4 decimal places) - no extra text
    Serial.print(ax, 4);
    Serial.print(",");
    Serial.print(ay, 4);
    Serial.print(",");
    Serial.println(az, 4);
  }

  delay(10); // ~100 Hz sampling rate
}
