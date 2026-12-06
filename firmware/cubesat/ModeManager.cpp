// ModeManager.cpp
// Implementation of the CubeSat mode state machine.

#include "ModeManager.h"

namespace {

// Faults that send the satellite to SAFE (from BOOT or NOMINAL).
bool isSafeFault(Reason reason) {
  switch (reason) {
    case Reason::SELF_TEST_FAILED:
    case Reason::BOOT_TIMEOUT:
    case Reason::BATTERY_LOW:
    case Reason::TEMPERATURE_OUT_OF_RANGE:
    case Reason::COMMS_LOSS:
    case Reason::SUBSYSTEM_FAILURE:
    case Reason::CMD_FORCE_SAFE:
      return true;
    default:
      return false;
  }
}

}  // namespace

ModeManager::ModeManager(uint32_t bootTimeoutMs)
    : bootTimeoutMs_(bootTimeoutMs),
      mode_(Mode::BOOT),
      lastReason_(Reason::POWER_ON),
      modeEnteredAtMs_(0),
      transitionCount_(0),
      listener_(nullptr) {}

void ModeManager::begin(uint32_t nowMs) {
  mode_ = Mode::BOOT;
  lastReason_ = Reason::POWER_ON;
  modeEnteredAtMs_ = nowMs;
  transitionCount_ = 0;
}

bool ModeManager::isTransitionAllowed(Mode from, Mode to, Reason reason) {
  // Staying in the same mode is not a transition.
  if (from == to) {
    return false;
  }

  // Battery critical always wins: any flight mode can go to LOW_POWER.
  // MAINTENANCE is excluded because it is a bench-only mode on USB power.
  if (to == Mode::LOW_POWER) {
    return reason == Reason::BATTERY_CRITICAL && from != Mode::MAINTENANCE;
  }

  switch (from) {
    case Mode::BOOT:
      if (to == Mode::NOMINAL)     return reason == Reason::SELF_TEST_OK;
      if (to == Mode::SAFE)        return isSafeFault(reason);
      if (to == Mode::MAINTENANCE) return reason == Reason::CMD_MAINTENANCE;
      return false;

    case Mode::NOMINAL:
      if (to == Mode::SAFE) return isSafeFault(reason);
      return false;

    case Mode::SAFE:
      // Climbing back to NOMINAL needs an explicit ground command.
      if (to == Mode::NOMINAL) return reason == Reason::CMD_GO_NOMINAL;
      return false;

    case Mode::LOW_POWER:
      // Never straight back to NOMINAL: always go through SAFE first.
      if (to == Mode::SAFE) return reason == Reason::BATTERY_RECOVERED;
      return false;

    case Mode::MAINTENANCE:
      if (to == Mode::BOOT) return reason == Reason::CMD_EXIT_MAINTENANCE;
      return false;
  }
  return false;
}

bool ModeManager::requestTransition(Mode to, Reason reason, uint32_t nowMs) {
  if (!isTransitionAllowed(mode_, to, reason)) {
    return false;
  }
  enterMode(to, reason, nowMs);
  return true;
}

void ModeManager::update(uint32_t nowMs) {
  // Unsigned subtraction keeps this correct when millis() wraps around.
  if (mode_ == Mode::BOOT && timeInModeMs(nowMs) >= bootTimeoutMs_) {
    requestTransition(Mode::SAFE, Reason::BOOT_TIMEOUT, nowMs);
  }
}

void ModeManager::enterMode(Mode to, Reason reason, uint32_t nowMs) {
  Mode from = mode_;
  mode_ = to;
  lastReason_ = reason;
  modeEnteredAtMs_ = nowMs;
  transitionCount_++;
  if (listener_ != nullptr) {
    listener_(nowMs, from, to, reason);
  }
}
