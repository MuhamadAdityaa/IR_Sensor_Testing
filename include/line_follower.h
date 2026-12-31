#pragma once

#include <stdint.h>

namespace robot {
enum class Command { None, Start, Stop, TestLeft, TestRight };
enum class Mode {
  Idle, Starting, Follow, Cross, Search, TestLeft, TestRight,
  NotCentered, Lost, TooWide, Finished
};

struct Wheels {
  uint8_t left;
  uint8_t right;
};

// Bit paling kiri adalah IR1. Nilai 1 selalu berarti garis hitam.
class LineFilter {
 public:
  uint8_t sample(uint8_t raw, bool blackIsHigh);

 private:
  uint8_t previous_ = 0;
  uint8_t older_ = 0;
};

// Logika robot mandiri, tanpa akses GPIO. Panggil step() setiap kPeriodMs.
class LineFollower {
 public:
  Wheels step(uint32_t now, uint8_t line, Command command = Command::None);
  bool active() const;
  Mode mode() const { return mode_; }
  unsigned crossings() const { return crossings_; }

 private:
  Wheels stop(Mode reason);
  Wheels follow(uint32_t now, uint8_t line);
  Wheels cross(uint32_t now, bool allBlack);
  Wheels search(uint32_t now);

  Mode mode_ = Mode::Idle;
  uint32_t modeSince_ = 0;
  uint32_t lastOffCenter_ = 0;
  uint32_t lastTurn_ = 0;
  uint32_t lastWide_ = 0;
  uint32_t allBlackSince_ = 0;
  bool wasAllBlack_ = false;
  bool crossingCounted_ = false;
  unsigned crossings_ = 0;
  int direction_ = 0;
  float error_ = 0;
  float derivative_ = 0;
};
}  // namespace robot
