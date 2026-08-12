#include <Wire.h>
#include "Adafruit_VL53L0X.h"

// Pin definitions matching your wiring
#define PIR_PIN    D1  // Motion sensor OUT
#define BUZZER_PIN D2  // Buzzer (+)

Adafruit_VL53L0X lox = Adafruit_VL53L0X();

void setup() {
  Serial.begin(115200);

  // Wait up to 3s for Serial Monitor to connect
  unsigned long start = millis();
  while (!Serial && (millis() - start < 3000));

  Serial.println("\n=== XIAO ESP32-S3 Hardware Diagnostic ===");

  // Configure pins
  pinMode(PIR_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  // Test Buzzer with two quick beeps on boot
  digitalWrite(BUZZER_PIN, HIGH);
  delay(100);
  digitalWrite(BUZZER_PIN, LOW);
  delay(100);
  digitalWrite(BUZZER_PIN, HIGH);
  delay(100);
  digitalWrite(BUZZER_PIN, LOW);

  // Initialize I2C for VL53L0X (D4=SDA, D5=SCL)
  Wire.begin();
  if (!lox.begin()) {
    Serial.println("ERROR: Failed to boot VL53L0X sensor! Check SDA/SCL wiring.");
    while (1) delay(1000);
  }

  Serial.println("VL53L0X Distance Sensor initialized successfully.");
  Serial.println("Testing active. Move your hand near the sensors...\n");
}

void loop() {
  // 1. Read Distance Sensor
  VL53L0X_RangingMeasurementData_t measure;
  lox.rangingTest(&measure, false);

  int distance_mm = -1;
  if (measure.RangeStatus != 4) { // Status 4 means out of range
    distance_mm = measure.RangeMilliMeter;
  }

  // 2. Read Motion Sensor
  bool motionDetected = digitalRead(PIR_PIN);

  // 3. Serial Print Output
  Serial.printf("Distance: %4d mm | Motion: %s\n", 
                distance_mm, 
                motionDetected ? "DETECTED! [HIGH]" : "Clear [LOW]");

  // 4. Trigger Buzzer if object is closer than 150mm (15cm) OR motion detected
  if ((distance_mm > 0 && distance_mm < 150) || motionDetected) {
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(BUZZER_PIN, LOW);
  }

  delay(200);
}