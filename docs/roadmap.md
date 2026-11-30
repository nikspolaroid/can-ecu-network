# Roadmap

Each phase gives you a working demo and something concrete to say in an interview.

| Phase | Goal | Done when | Interview talking point |
|---|---|---|---|
| **0 · Setup** (week 1) | Toolchain, blink on all 4 boards, `pio test -e native` green | CI badge is green | PlatformIO, Unity, GitHub Actions |
| **1 · First frames** (week 2) | Sensor ESP32 → Gateway ESP32 → `can_monitor.py` | Decoded `SensorData` on the laptop | CAN bit timing, termination, TWAI driver |
| **2 · STM32 on the bus** (week 3) | Central ECU receives 0x100 and sends 0x200/0x300 | Servo follows the pot | bxCAN, HAL, acceptance filters, Nucleo |
| **3 · Robustness** (week 4) | E2E checks, timeouts, safe state, DTCs | Unplug the sensor: servo goes to 0°, DTC set | Fault reactions, ISO 26262 ideas, AUTOSAR E2E |
| **4 · Diagnostics** (week 5) | UDS via `uds_tester.py` | Read DIDs and DTC count, clear DTCs | ISO 14229, ISO 15765-2, NRCs |
| **5 · Stretch goals** | Pick 1–2 | | |

## Stretch goals (choose by the role you are targeting)
- **Automotive SW (Bosch, Conti, ZF, Vector, ETAS):**
  - Full ISO-TP multi-frame (First Frame, Flow Control, Consecutive Frame), then `0x19 02` and a 17-byte VIN DID.
    You can then test against `udsoncan` + `can-isotp`.
  - FreeRTOS on the STM32: one task per cycle, a CAN RX queue, and measured jitter.
  - `0x34/0x36/0x37` bootloader: flash the sensor ESP32 over CAN.
  - MISRA-C check with `cppcheck --addon=misra`, tracked in CI.
- **Test / validation (HIL roles):** a pytest suite that uses the gateway as the test interface (inject frames, assert reactions),
  plus fault injection (bad CRC, stopped counter, bus-off recovery).
- **Ethernet / IoT:** the gateway also publishes signals over Wi-Fi with MQTT or a small web dashboard.
  Tie this to Automotive Ethernet / SOME/IP in the write-up.
- **Data:** log to BLF/MF4 with `python-can` and feed it into `can-diag-agent`.

## Measurements worth putting in the README
- Bus load at 500 kbit/s (scope or SavvyCAN)
- Cycle-time jitter of 0x100 (`can_monitor.py --stats`)
- Fault reaction time: from the sensor being unplugged to the servo reaching its safe position
