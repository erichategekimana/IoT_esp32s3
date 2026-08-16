#include <Wire.h>
#include "Adafruit_VL53L0X.h"

// ==========================================
// PIN DEFINITIONS
// ==========================================
#define SPEAKER_PIN  D1  // Transistor-driven Phone Speaker
#define BUZZER_PIN   D2  // Piezo Buzzer (+)
#define VIBRATOR_PIN D3  // Transistor-driven Coin Vibration Motor

Adafruit_VL53L0X lox = Adafruit_VL53L0X();

void setup() {
  Serial.begin(115200);

  // Wait up to 3 seconds for Serial Monitor connection
  unsigned long start = millis();
  while (!Serial && (millis() - start < 3000));

  Serial.println("\n==========================================");
  Serial.println("   XIAO ESP32-S3 COMPLETE HARDWARE TEST   ");
  Serial.println("==========================================");

  // Configure output pins
  pinMode(SPEAKER_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(VIBRATOR_PIN, OUTPUT);

  // ----------------------------------------------------
  // 1. BUZZER TEST (Two sharp clicks/beeps)
  // ----------------------------------------------------
  Serial.println("[1/4] Testing Buzzer (D2)...");
  digitalWrite(BUZZER_PIN, HIGH);
  delay(100);
  digitalWrite(BUZZER_PIN, LOW);
  delay(100);
  digitalWrite(BUZZER_PIN, HIGH);
  delay(100);
  digitalWrite(BUZZER_PIN, LOW);
  delay(400);

  // ----------------------------------------------------
  // 2. VIBRATOR TEST (Two tactile pulses)
  // ----------------------------------------------------
  Serial.println("[2/4] Testing Vibration Motor (D3)...");
  digitalWrite(VIBRATOR_PIN, HIGH);
  delay(250);
  digitalWrite(VIBRATOR_PIN, LOW);
  delay(150);
  digitalWrite(VIBRATOR_PIN, HIGH);
  delay(250);
  digitalWrite(VIBRATOR_PIN, LOW);
  delay(400);

  // ----------------------------------------------------
  // 3. SPEAKER TEST (Rising musical chime: C5 -> E5 -> G5)
  // ----------------------------------------------------
  Serial.println("[3/4] Testing Speaker (D1)...");
  tone(SPEAKER_PIN, 523, 150); // C5
  delay(160);
  tone(SPEAKER_PIN, 659, 150); // E5
  delay(160);
  tone(SPEAKER_PIN, 784, 300); // G5
  delay(350);
  noTone(SPEAKER_PIN);

  // ----------------------------------------------------
  // 4. VL53L0X DISTANCE SENSOR INITIALIZATION
  // ----------------------------------------------------
  Serial.println("[4/4] Initializing VL53L0X (D4/D5)...");
  Wire.begin();
  if (!lox.begin()) {
    Serial.println("ERROR: Failed to boot VL53L0X sensor! Check SDA (D4) and SCL (D5) wiring.");
    while (1) delay(1000);
  }
  Serial.println("VL53L0X Distance Sensor initialized successfully.");

  Serial.println("\n--- All diagnostic tests ready! ---");
  Serial.println("Move your hand in front of the sensor to test proximity feedback:\n");
}

void loop() {
  VL53L0X_RangingMeasurementData_t measure;
  lox.rangingTest(&measure, false);

  int distance_mm = -1;
  if (measure.RangeStatus != 4) { // Status 4 means out of range
    distance_mm = measure.RangeMilliMeter;
  }

  // Serial Diagnostic Logging
  if (distance_mm > 0) {
    Serial.printf("Distance: %4d mm | ", distance_mm);
  } else {
    Serial.print("Distance: Out of Range | ");
  }

  // ====================================================
  // PROXIMITY ALERT THRESHOLDS
  // ====================================================
  if (distance_mm > 0 && distance_mm <= 100) {
    // CRITICAL PROXIMITY (< 10 cm): Full vibration + high alert tone
    Serial.println("State: [CRITICAL CLOSE] -> Vibrator ON + High Tone");
    digitalWrite(VIBRATOR_PIN, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
    tone(SPEAKER_PIN, 1000); // 1 kHz continuous alarm
  } 
  else if (distance_mm > 100 && distance_mm <= 250) {
    // WARNING PROXIMITY (10 cm - 25 cm): Pulsed vibration + medium pitch
    Serial.println("State: [WARNING ZONE]  -> Pulsing Speaker");
    digitalWrite(VIBRATOR_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
    tone(SPEAKER_PIN, 440, 100); // Short 440 Hz pulse
  } 
  else {
    // SAFE ZONE / CLEAR
    Serial.println("State: [CLEAR]");
    digitalWrite(VIBRATOR_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
    noTone(SPEAKER_PIN);
  }

  delay(150);
}