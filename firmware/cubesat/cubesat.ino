// cubesat.ino
// CubeSat flight software, feature 1: mode state machine skeleton.
//
// What this sketch does:
//   - Starts in BOOT, runs a (simulated) self-test, then goes to NOMINAL or SAFE.
//   - Prints every mode transition on the serial port.
//   - Prints a heartbeat in each mode, showing what the mode will do later.
//   - Lets you simulate events and ground commands from the Serial Monitor,
//     so every transition can be tested on the kit.
//
// Real sensors, radio and deep-sleep are NOT used yet. They come in later
// features (see docs/operating-modes.md, section 5).
//
// Serial Monitor settings: 115200 baud, line ending "Newline".

#include "ModeManager.h"

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

const uint32_t SERIAL_BAUD = 115200;

// BOOT timeout (trigger T2). If BOOT is not finished after this time -> SAFE.
const uint32_t BOOT_TIMEOUT_MS = 60000;

// During this window at the start of BOOT you can type "maint" to enter
// MAINTENANCE, or "failtest" to make the self-test fail.
const uint32_t BOOT_COMMAND_WINDOW_MS = 5000;

// Heartbeat period in each mode (placeholder for the real periodic work).
const uint32_t NOMINAL_TICK_MS = 5000;
const uint32_t SAFE_TICK_MS = 10000;
const uint32_t LOW_POWER_TICK_MS = 15000;

// ---------------------------------------------------------------------------
// Global state
// ---------------------------------------------------------------------------

ModeManager modeManager(BOOT_TIMEOUT_MS);

bool simulateSelfTestFailure = false;  // Set by the "failtest" command
uint32_t lastTickMs = 0;               // Time of the last heartbeat

char commandBuffer[32];
uint8_t commandLength = 0;

// ---------------------------------------------------------------------------
// Logging
// ---------------------------------------------------------------------------

// Called by the ModeManager after every accepted transition.
void onModeTransition(uint32_t nowMs, Mode from, Mode to, Reason reason) {
  Serial.printf("[%lu ms] MODE %s -> %s (reason: %s)\n",
                (unsigned long)nowMs, modeToString(from), modeToString(to),
                reasonToString(reason));
  lastTickMs = nowMs;  // Restart the heartbeat timer in the new mode
}

void printStatus() {
  uint32_t now = millis();
  Serial.printf("Mode: %s | since: %lu s | last reason: %s | transitions: %lu\n",
                modeToString(modeManager.currentMode()),
                (unsigned long)(modeManager.timeInModeMs(now) / 1000),
                reasonToString(modeManager.lastReason()),
                (unsigned long)modeManager.transitionCount());
}

void printHelp() {
  Serial.println();
  Serial.println("Commands (type then press Enter):");
  Serial.println("  help          Show this list");
  Serial.println("  status        Show the current mode");
  Serial.println("Ground commands:");
  Serial.println("  safe          FORCE_SAFE command");
  Serial.println("  nominal       GO_NOMINAL command");
  Serial.println("Simulated events (until the real sensors exist):");
  Serial.println("  batlow        Battery low");
  Serial.println("  batcrit       Battery critical");
  Serial.println("  batok         Battery recovered");
  Serial.println("  temp          Temperature out of range");
  Serial.println("  comms         Communication loss");
  Serial.println("  fail          Critical subsystem failure");
  Serial.println("Lab / BOOT only:");
  Serial.println("  maint         Enter MAINTENANCE (first 5 s of BOOT)");
  Serial.println("  failtest      Make the BOOT self-test fail (first 5 s of BOOT)");
  Serial.println("  exit          Leave MAINTENANCE (restarts BOOT)");
  Serial.println("  reboot        Restart the board");
  Serial.println();
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

// Sends a transition request and reports when it is rejected.
void request(Mode to, Reason reason) {
  if (!modeManager.requestTransition(to, reason, millis())) {
    Serial.printf("Rejected: %s -> %s (reason: %s) is not allowed\n",
                  modeToString(modeManager.currentMode()), modeToString(to),
                  reasonToString(reason));
  }
}

bool inBootCommandWindow() {
  return modeManager.currentMode() == Mode::BOOT &&
         modeManager.timeInModeMs(millis()) < BOOT_COMMAND_WINDOW_MS;
}

void handleCommand(const char* cmd) {
  if (strcmp(cmd, "help") == 0) {
    printHelp();
  } else if (strcmp(cmd, "status") == 0) {
    printStatus();
  } else if (strcmp(cmd, "safe") == 0) {
    request(Mode::SAFE, Reason::CMD_FORCE_SAFE);
  } else if (strcmp(cmd, "nominal") == 0) {
    request(Mode::NOMINAL, Reason::CMD_GO_NOMINAL);
  } else if (strcmp(cmd, "batlow") == 0) {
    request(Mode::SAFE, Reason::BATTERY_LOW);
  } else if (strcmp(cmd, "batcrit") == 0) {
    request(Mode::LOW_POWER, Reason::BATTERY_CRITICAL);
  } else if (strcmp(cmd, "batok") == 0) {
    request(Mode::SAFE, Reason::BATTERY_RECOVERED);
  } else if (strcmp(cmd, "temp") == 0) {
    request(Mode::SAFE, Reason::TEMPERATURE_OUT_OF_RANGE);
  } else if (strcmp(cmd, "comms") == 0) {
    request(Mode::SAFE, Reason::COMMS_LOSS);
  } else if (strcmp(cmd, "fail") == 0) {
    request(Mode::SAFE, Reason::SUBSYSTEM_FAILURE);
  } else if (strcmp(cmd, "maint") == 0) {
    if (inBootCommandWindow()) {
      request(Mode::MAINTENANCE, Reason::CMD_MAINTENANCE);
    } else {
      Serial.println("Rejected: 'maint' only works in the first 5 s of BOOT. Use 'reboot'.");
    }
  } else if (strcmp(cmd, "failtest") == 0) {
    if (inBootCommandWindow()) {
      simulateSelfTestFailure = true;
      Serial.println("OK: the BOOT self-test will fail.");
    } else {
      Serial.println("Rejected: 'failtest' only works in the first 5 s of BOOT. Use 'reboot'.");
    }
  } else if (strcmp(cmd, "exit") == 0) {
    if (modeManager.requestTransition(Mode::BOOT, Reason::CMD_EXIT_MAINTENANCE, millis())) {
      simulateSelfTestFailure = false;  // Fresh BOOT
    } else {
      Serial.println("Rejected: 'exit' only works in MAINTENANCE.");
    }
  } else if (strcmp(cmd, "reboot") == 0) {
    Serial.println("Rebooting...");
    Serial.flush();
    ESP.restart();
  } else if (cmd[0] != '\0') {
    Serial.printf("Unknown command: '%s'. Type 'help'.\n", cmd);
  }
}

// Reads the serial port without blocking. Runs a command on each new line.
void readSerialCommands() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      commandBuffer[commandLength] = '\0';
      handleCommand(commandBuffer);
      commandLength = 0;
    } else if (commandLength < sizeof(commandBuffer) - 1) {
      commandBuffer[commandLength++] = (char)tolower(c);
    }
  }
}

// ---------------------------------------------------------------------------
// Mode behaviour
// ---------------------------------------------------------------------------

// Simulated self-test. Later: check radio, battery monitor and sensors.
bool runSelfTest() {
  return !simulateSelfTestFailure;
}

void runBoot(uint32_t now) {
  // Wait for the command window to close, then run the self-test once.
  if (modeManager.timeInModeMs(now) < BOOT_COMMAND_WINDOW_MS) {
    return;
  }
  Serial.println("BOOT: running self-test...");
  if (runSelfTest()) {
    modeManager.requestTransition(Mode::NOMINAL, Reason::SELF_TEST_OK, now);
  } else {
    modeManager.requestTransition(Mode::SAFE, Reason::SELF_TEST_FAILED, now);
  }
}

// Returns true once every "periodMs" while the satellite stays in a mode.
bool tickDue(uint32_t now, uint32_t periodMs) {
  if (now - lastTickMs >= periodMs) {
    lastTickMs = now;
    return true;
  }
  return false;
}

void runNominal(uint32_t now) {
  if (tickDue(now, NOMINAL_TICK_MS)) {
    Serial.println("[NOMINAL] tick: read all sensors, run payload, send beacon (not implemented yet)");
  }
}

void runSafe(uint32_t now) {
  if (tickDue(now, SAFE_TICK_MS)) {
    Serial.printf("[SAFE] tick: payload off, housekeeping only, health beacon (reason: %s)\n",
                  reasonToString(modeManager.lastReason()));
  }
}

void runLowPower(uint32_t now) {
  if (tickDue(now, LOW_POWER_TICK_MS)) {
    Serial.println("[LOW_POWER] tick: would deep-sleep and wake up to check the battery (not implemented yet)");
  }
}

// ---------------------------------------------------------------------------
// Arduino entry points
// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(SERIAL_BAUD);

  // Give the USB serial port up to 2 s to connect, so the first logs are not lost.
  uint32_t start = millis();
  while (!Serial && millis() - start < 2000) {
    delay(10);
  }

  Serial.println();
  Serial.println("=== CubeSat flight software: mode state machine ===");
  printHelp();

  modeManager.setListener(onModeTransition);
  modeManager.begin(millis());
  Serial.printf("[%lu ms] MODE -> BOOT (reason: %s)\n",
                (unsigned long)millis(), reasonToString(Reason::POWER_ON));
  Serial.println("BOOT: type 'maint' or 'failtest' in the next 5 s if needed.");
}

void loop() {
  uint32_t now = millis();

  readSerialCommands();
  modeManager.update(now);  // Time-based rules, e.g. BOOT timeout

  switch (modeManager.currentMode()) {
    case Mode::BOOT:        runBoot(now);     break;
    case Mode::NOMINAL:     runNominal(now);  break;
    case Mode::SAFE:        runSafe(now);     break;
    case Mode::LOW_POWER:   runLowPower(now); break;
    case Mode::MAINTENANCE: /* Waits for USB commands only */ break;
  }

  delay(10);
}
