#pragma once

#include <stdint.h>

// Dilihat dari belakang robot, menghadap ke arah maju.
namespace config {
constexpr uint8_t kSensorPins[] = {15, 2, 4, 16, 17};  // IR1 kiri ... IR5 kanan
constexpr bool kBlackIsHigh = true;  // Sesuaikan dari hasil DO pada hitam dan putih.
constexpr uint8_t kBootPin = 0;

struct MotorPins {
  uint8_t inA;
  uint8_t inB;
  uint8_t enable;
  bool inverted;
};

// Tukar false menjadi true hanya pada roda yang berputar mundur saat diuji.
constexpr MotorPins kRightMotor = {21, 19, 23, false};  // Motor 1, IN1/IN2, ENA
constexpr MotorPins kLeftMotor = {18, 5, 22, false};    // Motor 2, IN3/IN4, ENB
constexpr uint32_t kPwmHz = 2000;
constexpr uint8_t kPwmBits = 8;

// Nilai awal untuk suplai motor yang SUDAH diregulasi ke 6 V, bukan 4S langsung.
constexpr int kMaxPwm = 195;
constexpr int kCruisePwm = 150;
constexpr int kCurveReduction = 25;  // Pengurangan per satu jarak antarsensor.
constexpr int kCrossPwm = 130;
constexpr int kSearchPwm = 140;
constexpr int kTestPwm = 125;
constexpr int kLeftTrim = 0;
constexpr int kRightTrim = 0;

// PD diskret. Kd mengalikan perubahan posisi per periode kontrol.
constexpr uint32_t kPeriodMs = 5;
constexpr float kKp = 52.0f;
constexpr float kKd = 56.0f;
constexpr float kDerivativeAlpha = 0.25f;

constexpr uint32_t kHoldBootMs = 1000;
constexpr uint32_t kStartDelayMs = 1000;
constexpr uint32_t kCenteredMs = 150;
constexpr uint32_t kTestMs = 350;
constexpr uint32_t kCurveGapMs = 45;
constexpr uint32_t kStraightGapMs = 200;
constexpr uint32_t kDirectionMemoryMs = 250;
constexpr uint32_t kLostStopMs = 400;
constexpr uint32_t kWideConfirmMs = 25;
constexpr uint32_t kExitCrossMs = 35;
constexpr uint32_t kRearmCrossMs = 100;
constexpr uint32_t kWideStopMs = 500;

// Mulai sesudah garis START. Enam simpang dilewati dua kali, lalu FINISH.
// Isi 0 untuk mengikuti garis tanpa berhenti berdasarkan hitungan simpang.
constexpr unsigned kFinishCrossing = 13;

static_assert(kMaxPwm > 0 && kMaxPwm < (1 << kPwmBits), "Batas PWM tidak valid");
static_assert(kCenteredMs <= kStartDelayMs, "Waktu stabil melebihi jeda mulai");
static_assert(kCurveGapMs < kLostStopMs && kStraightGapMs < kLostStopMs,
              "Waktu pencarian tidak valid");
}  // namespace config
