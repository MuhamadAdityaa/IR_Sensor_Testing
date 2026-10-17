
#include <Arduino.h>

#define IR_PIN 4

// Umumnya modul aktif LOW saat mendeteksi.
// Jika hasilnya terbalik, ganti menjadi HIGH.
#define DETECTED_LEVEL LOW

void setup()
{
  Serial.begin(115200);
  pinMode(IR_PIN, INPUT);
}

void loop()
{
  static int lastDetected = -1;

  int value = digitalRead(IR_PIN);
  int detected = (value == DETECTED_LEVEL);

  if (detected != lastDetected)
  {
    Serial.println(detected ? "DETECTED" : "CLEAR");
    lastDetected = detected;
  }

  delay(20);
}