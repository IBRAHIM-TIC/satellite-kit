# Satellite Kit: CubeSat Flight Software

Flight software for our CubeSat kit, running on an **ESP32-S3-WROOM-1** module (Arduino framework).

## Repository layout

```
docs/
  operating-modes.md        Modes of the satellite and what makes it switch (read this first)
firmware/
  cubesat/                  Arduino sketch folder (open cubesat.ino in the Arduino IDE)
    cubesat.ino             Main program
    Modes.h / Modes.cpp     List of modes and transition reasons
    ModeManager.h / .cpp    Mode state machine (no Arduino code, unit-tested on PC)
tests/
  test_mode_manager.cpp     Unit tests for the state machine (run on a PC)
```

## Build and flash (Arduino IDE)

1. Install the ESP32 boards: **File → Preferences → Additional boards manager URLs**, add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`,
   then **Tools → Board → Boards Manager**, search **esp32** (by Espressif) and install it.
2. Open `firmware/cubesat/cubesat.ino`.
3. **Tools → Board → esp32 → ESP32S3 Dev Module**.
4. **Tools → USB CDC On Boot → Enabled** if you use the native USB port of the board.
5. Select the port and click **Upload**.
6. Open the **Serial Monitor**: 115200 baud, line ending **Newline**. Type `help`.

## Run the unit tests (PC)

From the repository root, with g++ installed:

```
g++ -std=c++17 -Wall -Wextra -I firmware/cubesat tests/test_mode_manager.cpp firmware/cubesat/ModeManager.cpp firmware/cubesat/Modes.cpp -o test_mode_manager
./test_mode_manager
```

Expected last line: `59 checks, 0 failures`.

## How we work

- `main` is protected: nobody pushes to it directly.
- One feature = one branch = one Pull Request. Branch names: `feature/<short-name>`.
- A feature is merged only after it has been **tested on the satellite kit** and **reviewed**.
- Code comments are written in **English only**.

The planned features and their order are listed in [docs/operating-modes.md](docs/operating-modes.md), section 5.
