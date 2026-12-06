// test_mode_manager.cpp
// Unit tests for the mode state machine. They run on a PC, not on the board.
//
// Build and run from the repository root:
//   g++ -std=c++17 -Wall -Wextra -I firmware/cubesat tests/test_mode_manager.cpp firmware/cubesat/ModeManager.cpp firmware/cubesat/Modes.cpp -o test_mode_manager
//   ./test_mode_manager

#include <cstdio>

#include "ModeManager.h"

static int failures = 0;
static int checks = 0;

#define CHECK(condition)                                              \
  do {                                                                \
    checks++;                                                         \
    if (!(condition)) {                                               \
      failures++;                                                     \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
    }                                                                 \
  } while (0)

// Records the last transition seen by the listener.
static int listenerCalls = 0;
static Mode lastFrom = Mode::BOOT;
static Mode lastTo = Mode::BOOT;
static Reason lastListenerReason = Reason::POWER_ON;

static void recordTransition(uint32_t, Mode from, Mode to, Reason reason) {
  listenerCalls++;
  lastFrom = from;
  lastTo = to;
  lastListenerReason = reason;
}

static void testStartsInBoot() {
  ModeManager m;
  m.begin(0);
  CHECK(m.currentMode() == Mode::BOOT);
  CHECK(m.lastReason() == Reason::POWER_ON);
  CHECK(m.transitionCount() == 0);
}

static void testBootToNominalOnSelfTestOk() {
  ModeManager m;
  m.begin(0);
  CHECK(m.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, 100));
  CHECK(m.currentMode() == Mode::NOMINAL);
}

static void testBootCannotGoNominalWithoutSelfTest() {
  ModeManager m;
  m.begin(0);
  CHECK(!m.requestTransition(Mode::NOMINAL, Reason::CMD_GO_NOMINAL, 100));
  CHECK(m.currentMode() == Mode::BOOT);
}

static void testBootToSafeOnSelfTestFailure() {
  ModeManager m;
  m.begin(0);
  CHECK(m.requestTransition(Mode::SAFE, Reason::SELF_TEST_FAILED, 100));
  CHECK(m.currentMode() == Mode::SAFE);
}

static void testBootTimeout() {
  ModeManager m(1000);
  m.begin(0);
  m.update(999);
  CHECK(m.currentMode() == Mode::BOOT);
  m.update(1000);
  CHECK(m.currentMode() == Mode::SAFE);
  CHECK(m.lastReason() == Reason::BOOT_TIMEOUT);
}

static void testBootTimeoutSurvivesMillisWrap() {
  ModeManager m(1000);
  m.begin(0xFFFFFF00u);   // 256 ms before millis() wraps to 0
  m.update(0x000002E7u);  // 999 ms later, after the wrap
  CHECK(m.currentMode() == Mode::BOOT);
  m.update(0x000002E8u);  // 1000 ms later
  CHECK(m.currentMode() == Mode::SAFE);
}

static void testNominalFaultsGoToSafe() {
  const Reason faults[] = {Reason::BATTERY_LOW, Reason::TEMPERATURE_OUT_OF_RANGE,
                           Reason::COMMS_LOSS, Reason::SUBSYSTEM_FAILURE,
                           Reason::CMD_FORCE_SAFE};
  for (Reason fault : faults) {
    ModeManager m;
    m.begin(0);
    m.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, 10);
    CHECK(m.requestTransition(Mode::SAFE, fault, 20));
    CHECK(m.currentMode() == Mode::SAFE);
    CHECK(m.lastReason() == fault);
  }
}

static void testSafeToNominalOnlyByGroundCommand() {
  ModeManager m;
  m.begin(0);
  m.requestTransition(Mode::SAFE, Reason::SELF_TEST_FAILED, 10);
  CHECK(!m.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, 20));
  CHECK(!m.requestTransition(Mode::NOMINAL, Reason::BATTERY_RECOVERED, 20));
  CHECK(m.currentMode() == Mode::SAFE);
  CHECK(m.requestTransition(Mode::NOMINAL, Reason::CMD_GO_NOMINAL, 30));
  CHECK(m.currentMode() == Mode::NOMINAL);
}

static void testBatteryCriticalFromEveryFlightMode() {
  // From BOOT
  ModeManager a;
  a.begin(0);
  CHECK(a.requestTransition(Mode::LOW_POWER, Reason::BATTERY_CRITICAL, 10));

  // From NOMINAL
  ModeManager b;
  b.begin(0);
  b.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, 10);
  CHECK(b.requestTransition(Mode::LOW_POWER, Reason::BATTERY_CRITICAL, 20));

  // From SAFE
  ModeManager c;
  c.begin(0);
  c.requestTransition(Mode::SAFE, Reason::BATTERY_LOW, 10);
  CHECK(c.requestTransition(Mode::LOW_POWER, Reason::BATTERY_CRITICAL, 20));
}

static void testLowPowerOnlyGoesToSafe() {
  ModeManager m;
  m.begin(0);
  m.requestTransition(Mode::LOW_POWER, Reason::BATTERY_CRITICAL, 10);
  CHECK(!m.requestTransition(Mode::NOMINAL, Reason::CMD_GO_NOMINAL, 20));
  CHECK(!m.requestTransition(Mode::SAFE, Reason::CMD_FORCE_SAFE, 20));
  CHECK(m.currentMode() == Mode::LOW_POWER);
  CHECK(m.requestTransition(Mode::SAFE, Reason::BATTERY_RECOVERED, 30));
  CHECK(m.currentMode() == Mode::SAFE);
}

static void testLowPowerNeedsCriticalBattery() {
  ModeManager m;
  m.begin(0);
  m.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, 10);
  CHECK(!m.requestTransition(Mode::LOW_POWER, Reason::BATTERY_LOW, 20));
  CHECK(m.currentMode() == Mode::NOMINAL);
}

static void testMaintenanceOnlyFromBootAndExitsToBoot() {
  ModeManager m;
  m.begin(0);
  CHECK(m.requestTransition(Mode::MAINTENANCE, Reason::CMD_MAINTENANCE, 10));
  CHECK(!m.requestTransition(Mode::LOW_POWER, Reason::BATTERY_CRITICAL, 20));
  CHECK(!m.requestTransition(Mode::NOMINAL, Reason::CMD_GO_NOMINAL, 20));
  CHECK(m.requestTransition(Mode::BOOT, Reason::CMD_EXIT_MAINTENANCE, 30));
  CHECK(m.currentMode() == Mode::BOOT);

  ModeManager n;
  n.begin(0);
  n.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, 10);
  CHECK(!n.requestTransition(Mode::MAINTENANCE, Reason::CMD_MAINTENANCE, 20));
}

static void testSameModeIsRejected() {
  ModeManager m;
  m.begin(0);
  m.requestTransition(Mode::SAFE, Reason::BATTERY_LOW, 10);
  CHECK(!m.requestTransition(Mode::SAFE, Reason::CMD_FORCE_SAFE, 20));
  CHECK(m.lastReason() == Reason::BATTERY_LOW);
  CHECK(m.transitionCount() == 1);
}

static void testListenerAndTimeInMode() {
  ModeManager m;
  m.setListener(recordTransition);
  m.begin(0);
  listenerCalls = 0;
  m.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, 500);
  CHECK(listenerCalls == 1);
  CHECK(lastFrom == Mode::BOOT);
  CHECK(lastTo == Mode::NOMINAL);
  CHECK(lastListenerReason == Reason::SELF_TEST_OK);
  CHECK(m.timeInModeMs(1500) == 1000);

  // A rejected transition must not call the listener.
  m.requestTransition(Mode::MAINTENANCE, Reason::CMD_MAINTENANCE, 600);
  CHECK(listenerCalls == 1);
}

int main() {
  testStartsInBoot();
  testBootToNominalOnSelfTestOk();
  testBootCannotGoNominalWithoutSelfTest();
  testBootToSafeOnSelfTestFailure();
  testBootTimeout();
  testBootTimeoutSurvivesMillisWrap();
  testNominalFaultsGoToSafe();
  testSafeToNominalOnlyByGroundCommand();
  testBatteryCriticalFromEveryFlightMode();
  testLowPowerOnlyGoesToSafe();
  testLowPowerNeedsCriticalBattery();
  testMaintenanceOnlyFromBootAndExitsToBoot();
  testSameModeIsRejected();
  testListenerAndTimeInMode();

  std::printf("%d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
