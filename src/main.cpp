#include <Arduino.h>
#include <esp_arduino_version.h>

#include "config.h"
#include "line_follower.h"

namespace {
using namespace config;
using namespace robot;

LineFilter sensors;
LineFollower follower;
uint32_t lastTick = 0;
uint32_t lastReport = 0;
bool motorsReady = false;

// Arduino-ESP32 2.x mengatur duty berdasarkan kanal. Mulai 3.x memakai pin.
bool attachPwm(const MotorPins& motor, uint8_t channel) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  return ledcAttachChannel(motor.enable, kPwmHz, kPwmBits, channel);
#else
  if (ledcSetup(channel, kPwmHz, kPwmBits) == 0) {
    return false;
  }
  ledcAttachPin(motor.enable, channel);
  return true;
#endif
}

bool writePwm(const MotorPins& motor, uint8_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  return ledcWrite(motor.enable, duty);
#else
  ledcWrite(motor.enable == kLeftMotor.enable ? 0 : 1, duty);
  return true;
#endif
}

void disableMotor(const MotorPins& motor) {
  pinMode(motor.enable, OUTPUT);
  digitalWrite(motor.enable, LOW);
  pinMode(motor.inA, OUTPUT);
  pinMode(motor.inB, OUTPUT);
  digitalWrite(motor.inA, LOW);
  digitalWrite(motor.inB, LOW);
}

void setForward(const MotorPins& motor) {
  digitalWrite(motor.inA, motor.inverted ? LOW : HIGH);
  digitalWrite(motor.inB, motor.inverted ? HIGH : LOW);
}

bool setWheels(Wheels wheels) {
  const bool leftOk = writePwm(kLeftMotor, wheels.left);
  const bool rightOk = writePwm(kRightMotor, wheels.right);
  return leftOk && rightOk;
}

uint8_t readSensors() {
  uint8_t raw = 0;
  for (uint8_t pin : kSensorPins) {
    raw = (raw << 1) | (digitalRead(pin) == HIGH);
  }
  return raw;
}

// Setelah reset, BOOT harus dilepas dulu. Saat berjalan, tekan untuk berhenti.
// Menahan tombol untuk berhenti tidak boleh memulai robot lagi ketika dilepas.
Command readButton(uint32_t now) {
  static bool released = false;
  static bool pressed = false;
  static bool canStart = false;
  static uint32_t changedAt = 0;
  static uint32_t pressedAt = 0;
  const bool down = digitalRead(kBootPin) == LOW;
  if (down != pressed) {
    pressed = down;
    changedAt = now;
  }
  if (now - changedAt < 25) {
    return Command::None;
  }

  if (down && released) {
    released = false;
    pressedAt = now;
    canStart = !follower.active();
    if (!canStart) {
      return Command::Stop;
    }
  } else if (!down && !released) {
    released = true;
    if (canStart && now - pressedAt >= kHoldBootMs) {
      return Command::Start;
    }
  }
  return Command::None;
}

Command readCommand(uint32_t now) {
  Command command = readButton(now);
  // Satu huruf kapital di Serial Monitor. X selalu menang atas perintah lain.
  while (Serial.available() > 0) {
    const int key = Serial.read();
    if (key == 'X') {
      command = Command::Stop;
    } else if (command == Command::None && digitalRead(kBootPin) == HIGH) {
      switch (key) {
        case 'G': command = Command::Start; break;
        case 'L': command = Command::TestLeft; break;
        case 'R': command = Command::TestRight; break;
      }
    }
  }
  return command;
}

const char* modeName(Mode mode) {
  switch (mode) {
    case Mode::Idle: return "SIAP";
    case Mode::Starting: return "TUNGGU";
    case Mode::Follow: return "IKUT";
    case Mode::Cross: return "SIMPANG";
    case Mode::Search: return "CARI";
    case Mode::TestLeft: return "TES_KIRI";
    case Mode::TestRight: return "TES_KANAN";
    case Mode::NotCentered: return "BELUM_TENGAH";
    case Mode::Lost: return "HILANG";
    case Mode::TooWide: return "TERLALU_LEBAR";
    case Mode::Finished: return "FINISH";
  }
  return "?";
}

void printBits(uint8_t value) {
  for (uint8_t bit = 0b10000; bit != 0; bit >>= 1) {
    Serial.print((value & bit) ? '1' : '0');
  }
}

void report(uint8_t raw, uint8_t line, Wheels wheels) {
  Serial.print("DO=");
  printBits(raw);
  Serial.print(" GARIS=");
  printBits(line);
  Serial.printf(" MODE=%s PWM_KI=%u PWM_KA=%u SILANG=%u\n",
                modeName(follower.mode()), wheels.left, wheels.right, follower.crossings());
}
}  // namespace

void setup() {
  disableMotor(kLeftMotor);
  disableMotor(kRightMotor);
  Serial.begin(115200);
  pinMode(kBootPin, INPUT_PULLUP);
  for (uint8_t pin : kSensorPins) {
    pinMode(pin, INPUT);
  }

  motorsReady = attachPwm(kLeftMotor, 0) && attachPwm(kRightMotor, 1) && setWheels({0, 0});
  if (!motorsReady) {
    Serial.println("GAGAL PWM. Periksa koneksi dan reset.");
    return;
  }
  setForward(kLeftMotor);
  setForward(kRightMotor);
  Serial.println("Tahan BOOT 1 detik lalu lepas atau G untuk mulai. BOOT atau X untuk stop.");
  Serial.println("L / R untuk tes roda kiri / kanan. Angkat roda dahulu.");
}

void loop() {
  const uint32_t now = millis();
  if (!motorsReady || now - lastTick < kPeriodMs) {
    delay(1);
    return;
  }
  lastTick = now;

  const uint8_t raw = readSensors();
  const uint8_t line = sensors.sample(raw, kBlackIsHigh);
  const Wheels wheels = follower.step(now, line, readCommand(now));
  if (!setWheels(wheels)) {
    disableMotor(kLeftMotor);
    disableMotor(kRightMotor);
    motorsReady = false;
    Serial.println("PWM terputus. Motor dinonaktifkan sampai reset.");
    return;
  }
  if (now - lastReport >= 100) {
    lastReport = now;
    report(raw, line, wheels);
  }
}
