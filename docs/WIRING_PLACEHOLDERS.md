# Wiring / Pin Mapping (Placeholder)

> **Important:** this page is intentionally provisional.  
> Pin assignments are not finalized yet and may change.

## Status

- Current pin constants are implementation placeholders.
- Do **not** treat this as production wiring guidance.
- Final wiring documentation will be published after hardware validation.

## Placeholder Pin Groups

Based on current code structure in [lib/Config.h](../lib/Config.h), the project expects placeholders for:

- Receiver PWM input pins (speed / steer)
- Test PWM output pins (bench/simulation)
- Potentiometer ADC pins
- UART TX/RX pin pairs for hoverboard serial communication
- Transmitter joystick pins (X/Y/button)
- Calibration LED pin

## Recommended Workflow Until Finalization

1. Keep all hardware-facing changes isolated in [lib/Config.h](../lib/Config.h).
2. Record tested board-specific mappings in commit messages / PR notes.
3. Update this document only after a mapping is validated on real hardware.

## Future Final Version Should Include

- Board image + connector mapping
- Confirmed GPIO table (signal, direction, voltage notes)
- Boot/strapping pin caveats
- Receiver and transmitter wiring examples
- Validation checklist (power-up, neutral, failsafe, calibration trigger)

