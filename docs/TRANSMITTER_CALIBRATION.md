# Transmitter Calibration Flow

This document describes joystick calibration logic used by the ESP-NOW transmitter.

Implementation reference:

- [lib/Transmitter/EspNowTransmitter.cpp](../lib/Transmitter/EspNowTransmitter.cpp)
- [lib/Transmitter/Joystick.cpp](../lib/Transmitter/Joystick.cpp)

## Goals

- Keep neutral centered for stable command output.
- Capture usable min/max joystick ranges.
- Persist calibration so startup does not always require recalibration.

## Startup Behavior

During transmitter init:

1. Apply default calibration values.
2. Try loading persisted calibration from NVS (`Preferences`, namespace `joystick`).
3. If missing/invalid keys or values:
   - run calibration flow
   - save new values to NVS

## Runtime Calibration Trigger

- Long joystick button press triggers `calibrateJoystick()`.
- While calibrating:
  - normal send loop is paused (`m_isCalibrating`)
  - neutral command is sent
  - calibration LED is set high
- On completion or failure:
  - calibration LED is set low
  - normal loop resumes

## Calibration Stages

### 1) Neutral calibration

- Collect multiple samples
- Compute axis centers
- Validate centers are near expected midpoint

If neutral validation fails, calibration aborts.

### 2) Extremes calibration

- Collect samples over a longer interval
- Extract min/max for each axis
- Validate extremes/range thresholds

If extremes validation fails, calibration aborts.

### 3) Persist

Only when neutral + extremes both pass:

- save min/center/max/inverted for X and Y into NVS

## Stored Keys (NVS namespace: `joystick`)

- `x_min`, `x_center`, `x_max`, `x_inverted`
- `y_min`, `y_center`, `y_max`, `y_inverted`

## Operational Notes

- Calibration can take significant time due to sampling windows.
- During calibration, the main control send loop is intentionally paused.
- If you change joystick hardware, erase/update NVS calibration data.

