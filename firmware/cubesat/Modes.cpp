// Modes.cpp
// Converts modes and reasons to text for the serial logs.

#include "Modes.h"

const char* modeToString(Mode mode) {
  switch (mode) {
    case Mode::BOOT:        return "BOOT";
    case Mode::NOMINAL:     return "NOMINAL";
    case Mode::SAFE:        return "SAFE";
    case Mode::LOW_POWER:   return "LOW_POWER";
    case Mode::MAINTENANCE: return "MAINTENANCE";
  }
  return "UNKNOWN";
}

const char* reasonToString(Reason reason) {
  switch (reason) {
    case Reason::POWER_ON:                 return "POWER_ON";
    case Reason::SELF_TEST_OK:             return "SELF_TEST_OK";
    case Reason::SELF_TEST_FAILED:         return "SELF_TEST_FAILED";
    case Reason::BOOT_TIMEOUT:             return "BOOT_TIMEOUT";
    case Reason::BATTERY_LOW:              return "BATTERY_LOW";
    case Reason::BATTERY_CRITICAL:         return "BATTERY_CRITICAL";
    case Reason::BATTERY_RECOVERED:        return "BATTERY_RECOVERED";
    case Reason::TEMPERATURE_OUT_OF_RANGE: return "TEMPERATURE_OUT_OF_RANGE";
    case Reason::COMMS_LOSS:               return "COMMS_LOSS";
    case Reason::SUBSYSTEM_FAILURE:        return "SUBSYSTEM_FAILURE";
    case Reason::CMD_FORCE_SAFE:           return "CMD_FORCE_SAFE";
    case Reason::CMD_GO_NOMINAL:           return "CMD_GO_NOMINAL";
    case Reason::CMD_MAINTENANCE:          return "CMD_MAINTENANCE";
    case Reason::CMD_EXIT_MAINTENANCE:     return "CMD_EXIT_MAINTENANCE";
  }
  return "UNKNOWN";
}
