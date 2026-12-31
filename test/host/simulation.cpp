// Penghubung untuk simulate_track.py. Tidak ikut diunggah ke ESP32.
#include "config.h"
#include "line_follower.h"

namespace {
robot::LineFollower controller;
robot::LineFilter sensors;
}  // namespace

extern "C" uint32_t periodMs() {
  return config::kPeriodMs;
}

extern "C" unsigned advance(uint32_t now, uint8_t black, uint8_t* left, uint8_t* right,
                            bool* finished, bool* active) {
  if (now == 0) {
    controller = robot::LineFollower{};
    sensors = robot::LineFilter{};
  }

  const uint8_t line = sensors.sample(black, true);
  const auto command = now == 0 ? robot::Command::Start : robot::Command::None;
  const robot::Wheels pwm = controller.step(now, line, command);
  *left = pwm.left;
  *right = pwm.right;
  *finished = controller.mode() == robot::Mode::Finished;
  *active = controller.active();
  return controller.crossings();
}
