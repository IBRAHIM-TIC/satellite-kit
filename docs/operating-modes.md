# CubeSat Operating Modes

**Status:** Draft v0.1, for team review
**Flight computer:** ESP32-S3-WROOM-1 / WROOM-1U (datasheet v1.8)

This document defines the operating modes of the satellite, what the satellite does in each mode, and what makes it switch from one mode to another. It is the reference for the first software feature: the **mode state machine**.

> All threshold values marked **[TBD]** are placeholders. They must be calibrated with our real battery, radio and sensors before flight-like testing.

---

## 1. Overview

| Mode | Purpose | Who can enter it |
|------|---------|------------------|
| `BOOT` | Start up safely after any power-on or reset | Automatic (every reset) |
| `NOMINAL` | Normal mission: sensors, payload, telemetry, commands | Automatic from `BOOT`, or ground command from `SAFE` |
| `SAFE` | Survive: minimal activity, keep contact with the ground | Automatic on any fault, or ground command |
| `LOW_POWER` | Protect the battery when it is critically low | Automatic on critical battery only |
| `MAINTENANCE` | Lab-only mode for testing and debugging over USB | USB serial command only (never in flight) |

**Golden rule:** when in doubt, go to `SAFE`. The satellite may *fall* into SAFE on its own, but it should *climb back* to NOMINAL only when conditions are confirmed good (and, by default, only on a ground command).

---

## 2. State diagram

```mermaid
stateDiagram-v2
    [*] --> BOOT : power-on / reset

    BOOT --> NOMINAL : self-test OK and battery OK
    BOOT --> SAFE : self-test failed, battery low,\nboot loop, or BOOT timeout
    BOOT --> LOW_POWER : battery critical

    NOMINAL --> SAFE : fault detected\n(battery low, temperature,\ncomms loss, critical failure,\nFORCE_SAFE command)
    NOMINAL --> LOW_POWER : battery critical

    SAFE --> NOMINAL : GO_NOMINAL command\nand all checks OK
    SAFE --> LOW_POWER : battery critical

    LOW_POWER --> SAFE : battery recovered\nabove recovery threshold

    BOOT --> MAINTENANCE : USB command (lab only)
    MAINTENANCE --> BOOT : EXIT command / reset
```

Notes:
- There is **no direct path from `LOW_POWER` to `NOMINAL`**: we always pass through `SAFE` first.
- Any reset (watchdog, brownout, crash) always restarts in `BOOT`, never directly in another mode.

---

## 3. What happens in each mode

### 3.1 `BOOT`

**Goal:** start up, check health, and decide which mode to enter.

| Item | Setting |
|------|---------|
| CPU | Active, 80 MHz |
| Radio TX | Off |
| Sensors | Read once for the self-test |
| Max duration | 60 s **[TBD]**. If exceeded → `SAFE` |

Actions, in order:
1. Read the **reset reason** (power-on, watchdog, brownout, panic) and log it.
2. Increment the **boot counter** stored in non-volatile memory (NVS).
3. **Boot-loop check:** if there were more than 3 resets in 10 minutes **[TBD]** → `SAFE`.
4. Initialise the peripherals: I2C, ADC, UART/SPI to the radio, sensors.
5. **Self-test:** each subsystem answers (radio responds, battery ADC gives a plausible value, sensors respond).
6. Measure the battery voltage and the temperatures.
7. Choose the next mode:
   - battery critical → `LOW_POWER`
   - battery low, a critical self-test failed, or reset reason is watchdog/brownout → `SAFE`
   - everything OK → `NOMINAL`

### 3.2 `NOMINAL`

**Goal:** do the mission.

| Item | Setting |
|------|---------|
| CPU | Active, 160 MHz (modem-sleep current ≈ 28–67 mA per datasheet Table 6-6) |
| Sensors | All enabled; DHT and others read every 10 s **[TBD]** |
| Payload | On |
| Telemetry beacon | Every 30 s **[TBD]** |
| Commands | All ground commands accepted |
| Data logging | On (flash) |

Continuous checks (every cycle): battery voltage, temperatures, time since the last valid ground contact, subsystem health. Any check that fails triggers the matching transition (section 4).

### 3.3 `SAFE`

**Goal:** survive and stay reachable from the ground. Do as little as possible.

| Item | Setting |
|------|---------|
| CPU | 80 MHz, light-sleep between tasks (light-sleep ≈ 240 µA per datasheet Table 6-7) |
| Sensors | Housekeeping only: battery voltage, temperatures |
| Payload | **Off** |
| Telemetry beacon | Every 2 min **[TBD]**, health data only (mode, reason for SAFE, battery, temperature, boot counter) |
| Commands | Accepted, especially `GO_NOMINAL`, `REQUEST_STATUS`, `RESET` |
| Data logging | Errors and events only |

The beacon always includes the **reason** we entered SAFE, so the ground team knows what went wrong.

### 3.4 `LOW_POWER`

**Goal:** stop the battery from being fully drained.

| Item | Setting |
|------|---------|
| CPU | **Deep-sleep** (≈ 7–8 µA per datasheet Table 6-7) |
| Wake-up | RTC timer every 5 min **[TBD]** |
| On each wake-up | Measure battery → decide → go back to sleep (a few ms awake) |
| Radio TX | Off, or one very short beacon every N wake-ups **[TBD]** (radio TX is the biggest consumer) |
| Payload, sensors | Off |

The current mode and counters are kept in **RTC memory** (it survives deep-sleep) so the satellite remembers it is in `LOW_POWER` after each wake-up.

Option for later: the ULP co-processor can measure the battery during deep-sleep (≈ 170–190 µA) and wake the main CPU only when the battery has recovered.

### 3.5 `MAINTENANCE` (lab only)

**Goal:** let us test on the bench.

- Entered only via the **USB serial** port with a specific command.
- Lets us: force a mode, read and change thresholds, read logs, run a self-test, simulate a fault (for example a fake low battery).
- Must be **disabled in the flight build** (compile-time flag).

---

## 4. Transition triggers

### 4.1 Table of triggers

| # | From → To | Trigger | Default value **[TBD]** |
|---|-----------|---------|-------------------------|
| T1 | BOOT → NOMINAL | Self-test OK, battery OK, no boot loop | battery ≥ 3.7 V |
| T2 | BOOT → SAFE | Self-test failed, battery low, watchdog/brownout reset, boot loop, BOOT timeout | > 3 resets in 10 min; timeout 60 s |
| T3 | ANY → LOW_POWER | Battery critical | battery < 3.3 V, for 3 readings in a row |
| T4 | NOMINAL → SAFE | Battery low | battery < 3.5 V, for 3 readings in a row |
| T5 | NOMINAL → SAFE | Temperature out of range | board > 70 °C or < −20 °C |
| T6 | NOMINAL → SAFE | Communication loss: no valid ground command received | 24 h in flight (30 min for lab tests) |
| T7 | NOMINAL → SAFE | Critical subsystem failure (radio or battery monitor not responding) | 5 failed attempts in a row |
| T8 | NOMINAL → SAFE | Ground command `FORCE_SAFE` | n/a |
| T9 | SAFE → NOMINAL | Ground command `GO_NOMINAL` **and** all checks OK | battery ≥ 3.8 V, temperature in range |
| T10 | LOW_POWER → SAFE | Battery recovered | battery ≥ 3.6 V, for 3 readings in a row |

### 4.2 Design rules for the triggers

- **Hysteresis:** the threshold to leave a bad mode is higher than the threshold to enter it (for example: enter SAFE below 3.5 V, allow NOMINAL again only above 3.8 V). This prevents the satellite from switching back and forth.
- **Debounce:** a single bad reading must not change the mode. We require N consecutive bad readings (default 3).
- **Non-critical failures do not change the mode.** If the DHT sensor fails, we stay in NOMINAL, set an error flag in telemetry and keep going. Only *critical* failures (radio, power monitoring) trigger SAFE.
- **Every transition is logged** with: timestamp, old mode, new mode, reason code.
- **Priority:** if several triggers happen at once, the safest mode wins: `LOW_POWER` > `SAFE` > `NOMINAL`.

### 4.3 Notes from the ESP32-S3 datasheet

- Supply voltage VDD33: **3.0–3.6 V** (Table 6-2). The battery voltage thresholds above are for the *battery* (measured through an ADC voltage divider), not for the 3.3 V rail.
- Operating ambient temperature: **−40 to 85 °C** for most module versions, but only up to **65 °C** for versions with Octal PSRAM (R8, R16V). We need to confirm which exact module version is on our kits.
- The on-chip temperature sensor (−40 to 125 °C) measures the *chip* temperature, which is higher than ambient. Use it for chip protection, and an external sensor for the board/ambient temperature.
- The built-in Wi-Fi / Bluetooth LE radio draws up to **355 mA** peak in TX (Tables 6-4 and 6-5). If we use it for the downlink, it must be off in `SAFE` most of the time and always off in `LOW_POWER`.
- A **hardware watchdog** must be enabled in all modes, so a software freeze leads to a reset → `BOOT` → `SAFE`.

---

## 5. Features derived from this document

Each line is one feature, one branch and one Pull Request, in a suggested order:

| # | Feature | Branch | How to test on the kit |
|---|---------|--------|------------------------|
| 1 | Mode state machine skeleton (modes, transitions, logs over serial) | `feature/mode-state-machine` | Force transitions from the serial port and check the logs |
| 2 | Reset reason + boot counter in NVS | `feature/boot-diagnostics` | Press reset and check the counter increases; trigger a watchdog reset |
| 3 | Hardware watchdog | `feature/watchdog` | Simulate an infinite loop and check the board resets into SAFE |
| 4 | Battery voltage measurement (ADC) | `feature/battery-monitor` | Compare with a multimeter |
| 5 | Temperature monitoring (internal sensor + DHT) | `feature/temperature-monitor` | Heat or cool the sensor and check the readings |
| 6 | Battery and temperature triggers connected to the state machine | `feature/mode-triggers` | Use a variable power supply to cross the thresholds |
| 7 | LOW_POWER deep-sleep with RTC timer wake-up | `feature/low-power-mode` | Measure the current with a multimeter |
| 8 | Telemetry beacon (text first, then binary) | `feature/beacon-text`, then `feature/beacon-binary` | Receiver displays the beacon |
| 9 | Ground commands (`FORCE_SAFE`, `GO_NOMINAL`, ...) | `feature/ground-commands` | Send commands from the ground station |
| 10 | Communication-loss timer | `feature/comms-loss-timer` | Use a short lab timeout and check the switch to SAFE |
| 11 | MAINTENANCE mode over USB | `feature/maintenance-mode` | Run each USB command |

---

## 6. Open questions for the team

1. Which battery (chemistry, number of cells, capacity)? Needed to set the voltage thresholds.
2. Which radio do the kits use for the downlink (built-in Wi-Fi/BLE, LoRa, other)?
3. Which exact module version (for example N8R8)? It sets the maximum operating temperature.
4. DHT11 or DHT22? (DHT11 only works from 0 to 50 °C.)
5. Do we want SAFE → NOMINAL to also happen automatically after conditions have been good for a while, or only on a ground command?
