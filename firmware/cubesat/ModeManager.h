// ModeManager.h
// The CubeSat mode state machine.
//
// This class only decides WHICH mode the satellite is in and WHETHER a
// transition is allowed. It does not read sensors or talk to the radio:
// other modules detect events (low battery, ground command, ...) and call
// requestTransition() with the matching Reason.
//
// It has no Arduino dependency, so it can be unit-tested on a PC.
// Time is passed in as milliseconds (millis() on the board).

#pragma once

#include <stdint.h>
#include "Modes.h"

class ModeManager {
 public:
  // Called after every accepted transition (used for logging).
  typedef void (*TransitionListener)(uint32_t nowMs, Mode from, Mode to, Reason reason);

  // bootTimeoutMs: if the satellite is still in BOOT after this time,
  // it is forced into SAFE (see trigger T2 in docs/operating-modes.md).
  explicit ModeManager(uint32_t bootTimeoutMs = 60000);

  // Starts the state machine in BOOT. Call once at start-up.
  void begin(uint32_t nowMs);

  // Asks to switch to another mode. Returns true if the transition was
  // accepted, false if it is not allowed from the current mode.
  bool requestTransition(Mode to, Reason reason, uint32_t nowMs);

  // Applies the time-based rules (BOOT timeout). Call in every loop.
  void update(uint32_t nowMs);

  Mode currentMode() const { return mode_; }
  Reason lastReason() const { return lastReason_; }
  uint32_t transitionCount() const { return transitionCount_; }
  uint32_t timeInModeMs(uint32_t nowMs) const { return nowMs - modeEnteredAtMs_; }

  void setListener(TransitionListener listener) { listener_ = listener; }

  // The transition rules: is going from "from" to "to" for this reason allowed?
  static bool isTransitionAllowed(Mode from, Mode to, Reason reason);

 private:
  void enterMode(Mode to, Reason reason, uint32_t nowMs);

  uint32_t bootTimeoutMs_;
  Mode mode_;
  Reason lastReason_;
  uint32_t modeEnteredAtMs_;
  uint32_t transitionCount_;
  TransitionListener listener_;
};
