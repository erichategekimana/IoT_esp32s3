#include <Arduino.h>

#define SPEAKER_PIN D1 // Pin D1 drives the BC337 transistor circuit

// Musical scale notes (Hz)
const int scale[] = {
  262, // C4
  294, // D4
  330, // E4
  349, // F4
  392, // G4
  440, // A4
  494, // B4
  523  // C5
};

void setup() {
  Serial.begin(115200);

  // Wait up to 3 seconds for USB Serial connection
  unsigned long start = millis();
  while (!Serial && (millis() - start < 3000));

  Serial.println("\n=== XIAO ESP32-S3 Speaker Loop Test (Pin D1) ===");
  pinMode(SPEAKER_PIN, OUTPUT);
}

void loop() {
  Serial.println("1. Playing ascending scale...");
  for (int i = 0; i < 8; i++) {
    tone(SPEAKER_PIN, scale[i], 150);
    delay(180);
  }
  noTone(SPEAKER_PIN);
  delay(400);

  Serial.println("2. Playing descending scale...");
  for (int i = 7; i >= 0; i--) {
    tone(SPEAKER_PIN, scale[i], 150);
    delay(180);
  }
  noTone(SPEAKER_PIN);
  delay(400);

  Serial.println("3. Playing alert pulse...");
  for (int i = 0; i < 3; i++) {
    tone(SPEAKER_PIN, 1000, 100);
    delay(120);
    tone(SPEAKER_PIN, 1500, 100);
    delay(120);
  }
  noTone(SPEAKER_PIN);

  Serial.println("Loop finished. Pausing 1.5s before repeating...\n");
  delay(1500);
}