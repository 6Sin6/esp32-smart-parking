#ifndef PARKING_LOGIC_H
#define PARKING_LOGIC_H
#include <stdint.h>

namespace parking {
constexpr uint16_t kNearMm = 200;
constexpr uint16_t kFarMm = 500;
constexpr uint16_t kHysteresisMm = 20;
constexpr uint32_t kEchoTimeoutUs = 25000;
constexpr uint32_t kFreshMs = 300;
constexpr uint8_t kConfirm = 3;

inline uint32_t elapsed(uint32_t now, uint32_t then) { return now - then; }
inline uint16_t echoToMm(uint32_t us) {
  if (us == 0 || us >= kEchoTimeoutUs) return 0;
  const uint32_t mm = (us * 343U + 1000U) / 2000U;
  return (mm >= 20U && mm <= 4000U) ? static_cast<uint16_t>(mm) : 0;
}

enum class Zone : uint8_t { Fault, Far, Mid, Near };
inline Zone classify(uint16_t mm) {
  return mm < kNearMm ? Zone::Near : mm <= kFarMm ? Zone::Mid : Zone::Far;
}
inline const char *name(Zone z) {
  switch (z) {
    case Zone::Far: return "FAR";
    case Zone::Mid: return "MID";
    case Zone::Near: return "NEAR";
    default: return "FAULT";
  }
}

struct Distance {
  Zone zone = Zone::Fault;
  uint16_t mm = 0;
  uint32_t changed = 0;
  uint32_t lastGood = 0;
  uint8_t consecutiveGood = 0;
  uint8_t releaseCount = 0;
  Zone releaseZone = Zone::Fault;
  Zone recoveryZone = Zone::Far;

  void set(Zone next, uint32_t now) {
    if (next != zone) { zone = next; changed = now; }
    releaseCount = 0;
    releaseZone = Zone::Fault;
  }
  void invalidate(uint32_t now) {
    mm = 0;
    consecutiveGood = 0;
    recoveryZone = Zone::Far;
    set(Zone::Fault, now);
  }
  void expire(uint32_t now) {
    if (consecutiveGood != 0 && elapsed(now, lastGood) >= kFreshMs) invalidate(now);
  }
  void sample(uint32_t us, uint32_t now) {
    expire(now);
    const uint16_t value = echoToMm(us);
    if (!value) { invalidate(now); return; }
    lastGood = now;
    mm = value;
    if (consecutiveGood < kConfirm) ++consecutiveGood;
    Zone next = classify(value);
    if (zone == Zone::Fault) {
      if (static_cast<uint8_t>(next) > static_cast<uint8_t>(recoveryZone)) recoveryZone = next;
      if (consecutiveGood == kConfirm) set(recoveryZone, now);
      return;
    }
    // Escalate on the first closer reading. Relax only after three matching
    // farther readings beyond the release edge. A single long echo cannot clear red.
    if (static_cast<uint8_t>(next) > static_cast<uint8_t>(zone)) {
      set(next, now);
      return;
    }
    if ((zone == Zone::Near && value < kNearMm + kHysteresisMm) ||
        (zone == Zone::Mid && value <= kFarMm + kHysteresisMm)) next = zone;
    if (next == zone) { releaseCount = 0; releaseZone = Zone::Fault; return; }
    if (releaseZone != next) { releaseZone = next; releaseCount = 0; }
    if (++releaseCount == kConfirm) set(next, now);
  }
};

struct Button {
  bool stable = false;
  bool candidate = false;
  uint32_t changed = 0;
  void init(bool down, uint32_t now) { stable = candidate = down; changed = now; }
  bool sample(bool down, uint32_t now) {
    if (down != candidate) { candidate = down; changed = now; }
    if (candidate != stable && elapsed(now, changed) >= 35U) {
      stable = candidate;
      return stable;
    }
    return false;
  }
};

struct Ambient {
  // Raw ADC calibration for the example module: high ADC means dark.
  // Adjust on the installed module; do not treat ADC as a calibrated lux value.
  static constexpr int kDarkEnter = 1080;
  static constexpr int kDarkExit = 900;
  bool dark = false;
  uint8_t count = 0;
  void sample(int adc) {
    const bool transition = dark ? adc <= kDarkExit : adc >= kDarkEnter;
    if (!transition) { count = 0; return; }
    if (++count >= kConfirm) { dark = !dark; count = 0; }
  }
};

struct Outputs { bool green, yellow, red, white; uint16_t hz; };
inline Outputs outputs(const Distance &d, bool dark, bool muted, uint32_t now) {
  const uint32_t age = elapsed(now, d.changed);
  Outputs out{false, false, false, dark && now % 700U < 350U, 0};
  switch (d.zone) {
    case Zone::Fault: {
      const uint32_t t = age % 1200U;
      out.red = t < 600U;
      out.yellow = !out.red;
      if (t < 70U || (t >= 170U && t < 240U)) out.hz = 1150;
      break;
    }
    case Zone::Near:
      out.red = age % 205U < 150U;
      if (age % 205U < 105U) out.hz = 2500;
      break;
    case Zone::Mid:
      out.yellow = age % 650U < 450U;
      if (age % 650U < 105U) out.hz = 1900;
      break;
    case Zone::Far: out.green = age % 950U < 550U; break;
  }
  if (muted) out.hz = 0;
  return out;
}
} // namespace parking
#endif
