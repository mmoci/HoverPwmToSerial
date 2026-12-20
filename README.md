# HoverPwmToSerial

> **Current scope note:** despite the historical name, this project has evolved beyond only PWM-to-serial conversion.  
> It now contains a modular receiver/transmitter control stack for hoverboard control workflows, including ESP-NOW transport and joystick calibration.

## Overview

This PlatformIO project targets **ESP32-C3** and provides:

- **Receiver firmware** for hoverboard command generation:
  - PWM receiver mode
  - ESP-NOW receiver mode
- **Transmitter firmware** for joystick-based ESP-NOW command transmission
- Shared command/protocol definitions and safety handling (stale timeout, dead-band, command clamping)

The project is designed as an extension path around hoverboard control integration (related reference from upstream hoverboard firmware docs):  
https://github.com/EFeru/hoverboard-firmware-hack-FOC/

## Build Environments

Defined in [platformio.ini](./platformio.ini):

- `PWM_RECEIVER`
- `ESPNOW_RECEIVER`
- `ESPNOW_TRANSMITTER`
- `bench`

Default environment:

- `PWM_RECEIVER`

## Repository Layout

- `src/receiver/` – receiver firmware entrypoint
- `src/transmitter/` – transmitter firmware entrypoint
- `lib/Receiver/` – receiver implementations (PWM / ESP-NOW)
- `lib/Transmitter/` – joystick and ESP-NOW transmitter implementation
- `lib/Converter/` – command conversion/control loop logic
- `lib/Serial/` – hoverboard serial command generation/transmission
- `lib/Protocol/` – shared ESP-NOW packet format + CRC
- `lib/Config.h` – board pin/config constants

## Quick Start

### 1) Open in PlatformIO

Use VS Code + PlatformIO extension, open repository root.

### 2) Build

Examples:

```bash
platformio run -e PWM_RECEIVER
platformio run -e ESPNOW_RECEIVER
platformio run -e ESPNOW_TRANSMITTER
```

### 3) Upload

```bash
platformio run -e ESPNOW_TRANSMITTER -t upload
```

### 4) Monitor

```bash
platformio device monitor -b 115200
```

## ESP-NOW Protocol

Packet is defined in [lib/Protocol/EspNowProtocol.h](./lib/Protocol/EspNowProtocol.h):

- Start byte + version
- Reset flag
- Message counter
- Speed / steer commands
- CRC16 over payload

## Joystick Calibration (Transmitter)

Calibration behavior is implemented in [lib/Transmitter/EspNowTransmitter.cpp](./lib/Transmitter/EspNowTransmitter.cpp):

- On startup:
  1. apply defaults
  2. try load calibration from NVS
  3. if missing/invalid, run calibration and persist to NVS
- Long button press triggers runtime recalibration flow
- Calibration mode sends neutral command and pauses normal output loop

Detailed flow: see [docs/TRANSMITTER_CALIBRATION.md](./docs/TRANSMITTER_CALIBRATION.md)

## Hardware / Pinout (Placeholder)

Current pin mapping is still under active definition and should be treated as provisional.

See: [docs/WIRING_PLACEHOLDERS.md](./docs/WIRING_PLACEHOLDERS.md)

## Current Known Notes

- MAC address arrays in [lib/Config.h](./lib/Config.h) should be set to real hardware values before field deployment.
- `CALIBRATION_LED_PIN` is currently configurable through transmitter config; ensure selected pin is suitable for your board wiring/boot behavior.
- Project rename is planned (repository/folder rename), but postponed intentionally to keep current functional work stable.

## Known Limitations

- **Pin mapping is provisional:** hardware wiring and pin assignments are still placeholders and may change.
- **MAC placeholders are not production-safe:** default MAC arrays must be replaced with real device-specific values.
- **Calibration duration can be long:** full joystick calibration currently includes an extended sampling phase.

## Safety / Behavior Highlights

- Receiver stale timeout handling for speed/steer
- Dead-band around neutral
- Command clamping to protocol limits
- Slew-rate limiting before serial output
- Callback-safe send-status buffering in transmitter

## License

No project license file is currently defined in this repository.

