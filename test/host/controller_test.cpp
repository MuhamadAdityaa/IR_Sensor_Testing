#include <assert.h>
#include <initializer_list>
#include <stdio.h>

#include "config.h"
#include "line_follower.h"

using namespace config;
using namespace robot;

namespace {
struct Run {
  LineFollower controller;
  uint32_t now = 0;

  Wheels tick(uint8_t line, Command command = Command::None) {
    const Wheels wheels = controller.step(now, line, command);
    assert(wheels.left <= kMaxPwm && wheels.right <= kMaxPwm);
    now += kPeriodMs;
    return wheels;
  }

  Wheels hold(uint8_t line, uint32_t ms) {
    Wheels wheels{};
    for (uint32_t t = 0; t < ms; t += kPeriodMs) {
      wheels = tick(line);
    }
    return wheels;
  }

  void start() {
    tick(0b00100, Command::Start);
    hold(0b00100, kStartDelayMs);
    assert(controller.mode() == Mode::Follow);
  }
};

void assertOff(Wheels wheels) {
  assert(wheels.left == 0 && wheels.right == 0);
}

void testInputs() {
  for (bool high : {true, false}) {
    LineFilter filter;
    for (uint8_t mask = 0; mask < 32; ++mask) {
      const uint8_t raw = high ? mask : mask ^ 0b11111;
      filter.sample(raw, high);
      assert(filter.sample(raw, high) == mask);
      assert(filter.sample(raw ^ 0b11111, high) == mask);
      assert(filter.sample(raw, high) == mask);
    }
  }
}

void testStartStop() {
  Run run;
  assertOff(run.hold(0b00100, 2000));
  for (int line : {0, 0b10000, 0b11111, 0b10101}) {
    assertOff(run.tick(line, Command::Start));
    assertOff(run.hold(line, kStartDelayMs));
    assert(run.controller.mode() == Mode::NotCentered);
    assertOff(run.tick(0b00100));
  }
  run.tick(0b00100, Command::Start);
  assertOff(run.hold(0b00100, kStartDelayMs - kPeriodMs));
  assertOff(run.tick(0b00100, Command::Stop));
  const Wheels left = run.tick(0, Command::TestLeft);
  assert(left.left > 0 && left.right == 0);
  assertOff(run.hold(0, kTestMs));
  const Wheels right = run.tick(0, Command::TestRight);
  assert(right.right > 0 && right.left == 0);
  assertOff(run.tick(0, Command::Stop));
  run.start();
  assertOff(run.tick(0b00100, Command::Stop));
  assertOff(run.hold(0b00100, 1000));
}

void testSteering() {
  for (int mask = 0; mask < 32; ++mask) {
    Run run;
    run.start();
    run.hold(mask, 150);
    const Wheels wheels = run.tick(mask);
    if (mask == 0b00100 || mask == 0b01110 || mask == 0b10101 || mask == 0b00101) {
      assert(wheels.left == wheels.right && wheels.left > 0);
    }
    if (mask == 0b10000 || mask == 0b01000 || mask == 0b01100 || mask == 0b11000) {
      assert(wheels.left < wheels.right);
    }
    if (mask == 0b00001 || mask == 0b00010 || mask == 0b00110 || mask == 0b00011) {
      assert(wheels.left > wheels.right);
    }
  }
  Run run;
  run.start();
  const Wheels edge = run.tick(0b00001);
  assert(edge.left > edge.right);
  const Wheels split = run.tick(0b10001);
  assert(split.left > split.right);
}

void testRecovery() {
  Run run;
  run.now = UINT32_MAX - kStartDelayMs - 25;
  run.start();
  run.tick(0b10000);
  const Wheels searching = run.hold(0, 100);
  assert(searching.left == 0 && searching.right > 0);
  run.tick(0b00100);
  assert(run.controller.mode() == Mode::Follow);
  run.tick(0b00010);
  const Wheels right = run.hold(0, 100);
  assert(right.left > 0 && right.right == 0);
  assertOff(run.hold(0, kLostStopMs));
  assert(run.controller.mode() == Mode::Lost);
  assertOff(run.tick(0b00100));

  run.start();
  run.hold(0, 100);
  run.tick(0b00100);
  assert(run.controller.mode() == Mode::Follow);
  assertOff(run.hold(0, kStraightGapMs + kPeriodMs));
  assert(run.controller.mode() == Mode::Lost);
}

void testIntersections() {
  Run run;
  run.start();
  run.tick(0b11111);
  run.hold(0b00100, 200);
  assert(run.controller.crossings() == 0);
  run.hold(0b11110, 60);
  assert(run.controller.crossings() == 0);
  run.hold(0b11111, 60);
  run.hold(0b00100, 50);
  run.hold(0b01111, 60);
  run.hold(0b11111, 60);
  assert(run.controller.crossings() == 1);
  assertOff(run.hold(0b11111, kWideStopMs));
  assert(run.controller.mode() == Mode::TooWide);

  run.start();
  for (unsigned pass = 1; pass <= 13; ++pass) {
    run.hold(0b10101, 40);  // Tanda di sisi jalur.
    run.hold(0b00100, 200);
    const Wheels wheels = run.hold(0b11111, 85);
    assert(run.controller.crossings() == pass);
    if (pass == kFinishCrossing) {
      assertOff(wheels);
      assert(run.controller.mode() == Mode::Finished);
      assertOff(run.tick(0b00100));
      return;
    }
    assert(run.controller.mode() == Mode::Cross);
    assert(wheels.left == wheels.right && wheels.left > 0);
  }
}
}  // namespace

int main() {
  testInputs();
  testStartStop();
  testSteering();
  testRecovery();
  testIntersections();
  puts("OK: filter, start/stop, roda, 32 pola sensor, kehilangan garis, simpang dan finis");
}
