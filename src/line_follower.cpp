#include "line_follower.h"

#include <math.h>

#include "config.h"

namespace robot {
namespace {
using namespace config;

uint8_t limitPwm(int speed, int trim) {
  if (speed <= 0 || speed + trim <= 0) {
    return 0;
  }
  return static_cast<uint8_t>(speed + trim > kMaxPwm ? kMaxPwm : speed + trim);
}

Wheels drive(int left, int right) {
  return {limitPwm(left, kLeftTrim), limitPwm(right, kRightTrim)};
}

// Setiap kelompok sensor hitam berurutan menjadi satu kandidat garis.
// Pilih pusat terdekat dengan posisi terakhir agar tanda di sisi trek diabaikan.
float linePosition(uint8_t line, float previous) {
  float best = 0;
  float distance = 5;
  int index = 0;
  while (index < 5) {
    if ((line & (0b10000 >> index)) == 0) {
      ++index;
      continue;
    }

    const int first = index;
    while (index < 5 && (line & (0b10000 >> index))) {
      ++index;
    }
    const float center = (first + index - 1) * 0.5f - 2.0f;
    const float delta = fabsf(center - previous);
    if (delta < distance || (delta == distance && fabsf(center) < fabsf(best))) {
      best = center;
      distance = delta;
    }
  }
  return best;
}
}  // namespace

uint8_t LineFilter::sample(uint8_t raw, bool blackIsHigh) {
  const uint8_t current = (blackIsHigh ? raw : ~raw) & 0b11111;
  // Mayoritas dua dari tiga sampel untuk setiap bit, tanpa delay tambahan.
  const uint8_t result = (current & previous_) | (current & older_) | (previous_ & older_);
  older_ = previous_;
  previous_ = current;
  return result;
}

bool LineFollower::active() const {
  return mode_ == Mode::Starting || mode_ == Mode::Follow || mode_ == Mode::Cross ||
         mode_ == Mode::Search || mode_ == Mode::TestLeft || mode_ == Mode::TestRight;
}

Wheels LineFollower::stop(Mode reason) {
  mode_ = reason;
  return {0, 0};
}

Wheels LineFollower::step(uint32_t now, uint8_t line, Command command) {
  if (command == Command::Stop) {
    return stop(Mode::Idle);
  }
  if (!active()) {
    if (command == Command::None) {
      return {0, 0};
    }
    *this = LineFollower{};
    modeSince_ = now;
    lastOffCenter_ = now;
    if (command == Command::Start) {
      mode_ = Mode::Starting;
    } else {
      mode_ = command == Command::TestLeft ? Mode::TestLeft : Mode::TestRight;
    }
  }

  // Selisih unsigned tetap benar ketika millis() kembali ke nol.
  const uint32_t elapsed = now - modeSince_;
  if (mode_ == Mode::TestLeft || mode_ == Mode::TestRight) {
    if (elapsed >= kTestMs) {
      return stop(Mode::Idle);
    }
    return mode_ == Mode::TestLeft ? drive(kTestPwm, 0) : drive(0, kTestPwm);
  }

  if (mode_ == Mode::Starting) {
    const bool centered = (line & 0b00100) && !(line & 0b10001);
    if (!centered) {
      lastOffCenter_ = now;
    }
    if (elapsed < kStartDelayMs) {
      return {0, 0};
    }
    if (now - lastOffCenter_ < kCenteredMs) {
      return stop(Mode::NotCentered);
    }
  }

  const bool wide = line == 0b11110 || line == 0b01111 || line == 0b11111;
  if (wide) {
    lastWide_ = now;
  }
  if (wide || (mode_ == Mode::Cross && now - lastWide_ < kExitCrossMs)) {
    return cross(now, line == 0b11111);
  }
  if (line == 0) {
    return search(now);
  }
  return follow(now, line);
}

Wheels LineFollower::follow(uint32_t now, uint8_t line) {
  const float position = linePosition(line, error_);
  if (mode_ == Mode::Follow) {
    const float change = position - error_;
    derivative_ += kDerivativeAlpha * (change - derivative_);
  } else {
    derivative_ = 0;  // Hindari lonjakan koreksi saat garis ditemukan lagi.
  }
  mode_ = Mode::Follow;
  error_ = position;
  if (position != 0) {
    direction_ = position > 0 ? 1 : -1;
    lastTurn_ = now;
  }
  if (now - lastWide_ >= kRearmCrossMs) {
    crossingCounted_ = false;
  }

  // Posisi positif = garis di kanan. Percepat kiri dan perlambat kanan.
  const int base = kCruisePwm - static_cast<int>(kCurveReduction * fabsf(position));
  const int turn = static_cast<int>(roundf(kKp * position + kKd * derivative_));
  return drive(base + turn, base - turn);
}

Wheels LineFollower::cross(uint32_t now, bool allBlack) {
  if (mode_ != Mode::Cross) {
    mode_ = Mode::Cross;
    modeSince_ = now;
    wasAllBlack_ = false;
    direction_ = 0;
    error_ = 0;
  }
  const uint32_t elapsed = now - modeSince_;
  if (elapsed >= kWideStopMs) {
    return stop(Mode::TooWide);
  }
  // Empat sensor cukup untuk melaju lurus. Hitung hanya jika semua stabil hitam.
  if (allBlack && !wasAllBlack_) {
    allBlackSince_ = now;
  }
  wasAllBlack_ = allBlack;
  if (allBlack && !crossingCounted_ && now - allBlackSince_ >= kWideConfirmMs) {
    crossingCounted_ = true;
    ++crossings_;
    if (kFinishCrossing != 0 && crossings_ >= kFinishCrossing) {
      return stop(Mode::Finished);
    }
  }
  return drive(kCrossPwm, kCrossPwm);
}

Wheels LineFollower::search(uint32_t now) {
  if (mode_ != Mode::Search) {
    mode_ = Mode::Search;
    modeSince_ = now;
    if (now - lastTurn_ > kDirectionMemoryMs) {
      direction_ = 0;
    }
  }
  const uint32_t elapsed = now - modeSince_;
  if (elapsed < (error_ == 0 ? kStraightGapMs : kCurveGapMs)) {
    // Celah kecil atau pantulan pada sambungan lembar lintasan.
    const int turn = static_cast<int>(kKp * error_);
    return drive(kCrossPwm + turn, kCrossPwm - turn);
  }
  if (direction_ == 0 || elapsed >= kLostStopMs) {
    return stop(Mode::Lost);
  }
  // Belok ke arah terakhir tanpa membalik putaran roda.
  return direction_ < 0 ? drive(0, kSearchPwm) : drive(kSearchPwm, 0);
}
}  // namespace robot
