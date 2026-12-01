# can-ecu-network

![CI](https://github.com/nikspolaroid/can-ecu-network/actions/workflows/ci.yml/badge.svg)
![CAN](https://img.shields.io/badge/CAN-500%20kbit%2Fs-blue)
![UDS](https://img.shields.io/badge/UDS-ISO%2014229-blue)
![MCU](https://img.shields.io/badge/MCU-STM32F446%20%7C%20ESP32-green)

A small **automotive CAN network on real hardware**. An ESP32 sends E2E-protected sensor data at 500 kbit/s.
An STM32 Nucleo-F446RE acting as the vehicle ECU controls a servo, monitors faults, stores DTCs and answers
**UDS diagnostics (ISO 14229)**. The same ESP32 is also the **USB-CAN adapter (SLCAN)**, so a laptop can
watch and talk to the bus with `python-can`, `cantools` and SavvyCAN.

> Portfolio project for embedded / automotive internships (Werkstudent / Praktikum).
> It complements [`can-diag-agent`](https://github.com/nikspolaroid/can-diag-agent): this project produces **real** CAN traffic and DTCs.

## Architecture

```mermaid
flowchart LR
    P["2 potentiometers<br/>throttle, temperature"] --> E
    E["ESP32<br/>sensor node + SLCAN gateway"] -- "0x100 SensorData · 20 ms · E2E" --> BUS(("CAN bus<br/>500 kbit/s"))
    BUS -- "0x200 EcuStatus · 100 ms<br/>0x7E8 UDS response" --> E
    BUS <--> S["STM32 Nucleo-F446RE<br/>vehicle ECU<br/>control · DTCs · UDS server"]
    S --> SV["Servo + LD2 LED"]
    E <-- "USB serial (SLCAN)" --> PC["Laptop<br/>can_monitor.py · uds_tester.py · SavvyCAN"]
```

| Node | Board | Role | Shows these skills |
|---|---|---|---|
| Vehicle ECU | STM32 Nucleo-F446RE (bxCAN, HAL) | Servo control with Normal/Limp/Fault modes, timeout and E2E monitoring, DTC memory, UDS server on 0x7E0/0x7E8 | Bare-metal STM32, HAL, CAN bit timing, hardware filters, PWM, diagnostics, safe state |
| Sensor + gateway | ESP32 (TWAI) | Sends cyclic `SensorData` with alive counter and CRC; bridges the bus to USB with the Lawicel/SLCAN protocol | Cyclic scheduling, ADC, E2E protection, protocol implementation |

### Fault reactions on the ECU
| Condition | Mode | Servo | LD2 | DTC |
|---|---|---|---|---|
| All OK | Normal | 0–180° from throttle | on | – |
| Temperature > 80 °C | Limp | half range | slow blink | 0x010100 |
| No valid 0x100 for 100 ms | Fault (safe state) | 0° | fast blink | 0xC10000 |
| 3 E2E errors in a row | Fault (safe state) | 0° | fast blink | 0xC10100 |

## What is implemented
- `dbc/minivehicle.dbc` is the single source of truth for the communication matrix ([docs/can_matrix.md](docs/can_matrix.md)).
- `lib/can_msgs` packs and unpacks signals (Intel byte order, factor/offset, clamping).
- `lib/e2e` adds a CRC-8 SAE J1850 plus a 4-bit alive counter, in the style of AUTOSAR E2E Profile 1.
- `lib/uds` is a UDS server (single-frame ISO-TP) supporting `0x10 0x11 0x14 0x19/01 0x22 0x3E` with negative responses.
- Host-side unit tests (Unity, `pio test -e native`) cover all three libraries, and CI runs them on every push.
- `tools/` has a live DBC-decoded monitor with cycle-time statistics, and a UDS tester in Python.

## Status
| Phase | Topic | State |
|---|---|---|
| 0 | Toolchain, shared libraries, host unit tests, CI | ✅ done |
| 1 | ESP32 on USB: SLCAN gateway works with `can_monitor.py` | ⏳ |
| 2 | STM32 + ESP32 on the bus, servo follows the pot | ⏳ waiting for transceivers |
| 3 | Fault reactions and DTCs verified on hardware | ⏳ |
| 4 | UDS diagnostics end to end | ⏳ |
| 5 | Stretch: multi-frame ISO-TP, FreeRTOS, HIL test suite | ⏳ |

Details for each phase are in [docs/roadmap.md](docs/roadmap.md).

## Branches
| Branch | Purpose |
|---|---|
| `main` | Stable firmware, libraries, tools and docs |
| [`testing`](../../tree/testing) | System/HIL test plan and a pytest suite that drives the bus through the ESP32 |
| [`lab-assist`](../../tree/lab-assist) | Hardware bring-up checklist, troubleshooting table and lab log |
| [`teaching`](../../tree/teaching) | 10-module learning path (CAN physical layer to UDS and AUTOSAR), with exercises and interview questions |

## Getting started
```bash
# firmware (PlatformIO: VS Code extension or CLI)
pio test -e native                    # unit tests on your laptop, no hardware needed
pio run -e stm32_ecu  -t upload       # Nucleo-F446RE via its on-board ST-LINK
pio run -e esp32_node -t upload --upload-port /dev/cu.usbserial-XXXX

# PC tools (the ESP32's USB port is the CAN interface)
python3 -m venv .venv && source .venv/bin/activate
pip install -r tools/requirements.txt
python tools/can_monitor.py --port /dev/cu.usbserial-XXXX
python tools/uds_tester.py  --port /dev/cu.usbserial-XXXX
```

Wiring and the parts list are in [docs/wiring.md](docs/wiring.md).

## Repository layout
```
can-ecu-network/
├── platformio.ini          # environments: stm32_ecu, esp32_node, native (tests)
├── dbc/minivehicle.dbc     # communication matrix
├── lib/                    # hardware-independent C (unit-tested on the host)
│   ├── can_msgs/           #   signal pack/unpack, CAN IDs
│   ├── e2e/                #   CRC-8 + alive counter protection
│   └── uds/                #   ISO 14229 diagnostic server
├── src/
│   ├── stm32_ecu/          # STM32 HAL firmware: control, faults, UDS
│   └── esp32_node/         # ESP32: sensor + SLCAN gateway
├── test/                   # Unity tests for lib/
├── tools/                  # python-can monitor, UDS tester
└── docs/                   # CAN matrix, wiring, roadmap
```
