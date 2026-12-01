# Roadmap

Each phase ends with a working demo and a set of concepts you have practised.

| Phase | Goal | Done when | What you learn |
|---|---|---|---|
| **0 · Setup** (week 1) | Toolchain, blink on both boards, `pio test -e native` green | CI badge is green | PlatformIO, Unity, GitHub Actions |
| **1 · ESP32 gateway** (week 1) | ESP32 speaks SLCAN; `can_monitor.py` connects | Monitor opens the port | SLCAN protocol, python-can |
| **2 · Bus up** (week 2) | ESP32 + Nucleo on the bus | Servo follows the pot; 0x100 and 0x200 decoded on the laptop | CAN bit timing, termination, bxCAN, TWAI, hardware filters |
| **3 · Robustness** (week 3) | Fault reactions | Unplug CAN_H: servo goes to 0°, LD2 blinks fast, DTC set | Fault reactions, safe state, ISO 26262 ideas, AUTOSAR E2E |
| **4 · Diagnostics** (week 4) | UDS via `uds_tester.py` | Read DIDs and DTC count, clear DTCs | ISO 14229, ISO 15765-2, NRCs |
| **5 · Stretch goals** | Pick 1–2 | | |

## Stretch goals (choose by interest)
- **Automotive software:**
  - Full ISO-TP multi-frame (First Frame, Flow Control, Consecutive Frame), then `0x19 02` and a 17-byte VIN DID.
    You can then test against `udsoncan` + `can-isotp`.
  - FreeRTOS on the STM32: one task per cycle, a CAN RX interrupt with a queue, and measured jitter.
  - MISRA-C check with `cppcheck --addon=misra`, tracked in CI.
- **Test / validation (HIL):** a pytest suite on the laptop that injects frames through the ESP32 and asserts
  the ECU's reactions, plus fault injection (bad CRC, frozen counter, bus-off recovery).
- **Ethernet / IoT:** the ESP32 also publishes signals over Wi-Fi with MQTT or a small web dashboard.
  Compare this with how Automotive Ethernet / SOME/IP solves the same problem.
- **Data:** log to BLF with `can_monitor.py --log run.blf` and feed it into `can-diag-agent`.

## Measurements worth recording in the README
- Bus load at 500 kbit/s
- Cycle-time jitter of 0x100 (`can_monitor.py --stats`)
- Fault reaction time: from the CAN wire being pulled to the servo reaching 0°
