// Modes.h
// Operating modes of the CubeSat and the reasons for switching between them.
// See docs/operating-modes.md for the full description of each mode.

#pragma once

#include <stdint.h>

// The operating modes of the satellite.
enum class Mode : uint8_t {
  BOOT,         // Start-up after power-on or reset: self-test, then pick a mode
  NOMINAL,      // Normal mission: sensors, payload, telemetry, commands
  SAFE,         // Survival: minimal activity, keep contact with the ground
  LOW_POWER,    // Battery critical: deep-sleep, wake up only to check the battery
  MAINTENANCE   // Lab-only mode, controlled over USB
};

// Why a mode transition happened. Logged with every transition and,
// later, sent in the telemetry beacon so the ground knows what went wrong.
enum class Reason : uint8_t {
  POWER_ON,                  // First entry into BOOT
  SELF_TEST_OK,              // BOOT finished and everything is healthy
  SELF_TEST_FAILED,          // BOOT self-test found a critical problem
  BOOT_TIMEOUT,              // BOOT took too long
  BATTERY_LOW,               // Battery below the SAFE threshold
  BATTERY_CRITICAL,          // Battery below the LOW_POWER threshold
  BATTERY_RECOVERED,         // Battery back above the recovery threshold
  TEMPERATURE_OUT_OF_RANGE,  // Board or chip temperature outside limits
  COMMS_LOSS,                // No valid ground command for too long
  SUBSYSTEM_FAILURE,         // A critical subsystem (radio, power monitor) failed
  CMD_FORCE_SAFE,            // Ground command: go to SAFE
  CMD_GO_NOMINAL,            // Ground command: go back to NOMINAL
  CMD_MAINTENANCE,           // USB command: enter MAINTENANCE
  CMD_EXIT_MAINTENANCE       // USB command: leave MAINTENANCE (restarts BOOT)
};

// Human-readable names, used in serial logs.
const char* modeToString(Mode mode);
const char* reasonToString(Reason reason);
