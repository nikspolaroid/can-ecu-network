# can-ecu-network

![CI](https://github.com/nikspolaroid/can-ecu-network/actions/workflows/ci.yml/badge.svg)
![CAN](https://img.shields.io/badge/CAN-500%20kbit%2Fs-blue)
![UDS](https://img.shields.io/badge/UDS-ISO%2014229-blue)
![MCU](https://img.shields.io/badge/MCU-STM32F446%20%7C%20ESP32-green)

A **4-ECU automotive CAN network** on real hardware: an STM32 central ECU and three ESP32 nodes
exchange E2E-protected signals at 500 kbit/s and expose **UDS diagnostics (ISO 14229)**.
A laptop connects through one ESP32 acting as a **USB-CAN adapter (SLCAN)** for
`python-can`, `cantools` and SavvyCAN.

> Portfolio project for embedded / automotive internships (Werkstudent / Praktikum).
> It complements [`can-diag-agent`](../can-diag-agent): this project produces **real** CAN traffic and DTCs
> that the agent can analyse.

## Architecture

```mermaid
flowchart LR
    subgraph BUS["CAN bus · 500 kbit/s · 120 Ω at both ends"]
    end
    S["Sensor ECU<br/>ESP32 #1<br/>pot = throttle, temp"] -- "0x100 SensorData 20 ms" --> BUS
    BUS -- "0x100" --> C["Central ECU<br/>STM32 Nucleo<br/>control logic · DTCs · UDS server"]
    C -- "0x200 ActuatorCmd 20 ms<br/>0x300 CentralStatus 100 ms" --> BUS
    BUS -- "0x200" --> A["Actuator ECU<br/>ESP32 #2<br/>servo + LED, fail-safe"]
    A -- "0x210 ActuatorStatus 50 ms" --> BUS
    BUS <--> G["Gateway ECU<br/>ESP32 #3<br/>SLCAN USB-CAN bridge"]
    G <-- "USB serial" --> PC["Laptop<br/>python-can · cantools · UDS tester · SavvyCAN"]
```

| Node | Board | Role | Shows these skills |
|---|---|---|---|
| Central ECU | STM32 Nucleo-F446RE (bxCAN, HAL) | Control logic, timeout monitoring, DTC memory, UDS server on 0x7E0/0x7E8 | Bare-metal STM32, HAL, CAN bit timing, diagnostics |
| Sensor ECU | ESP32 #1 (TWAI) | Reads 2 pots, sends cyclic `SensorData` with alive counter + CRC | Cyclic scheduling, ADC, E2E protection |
| Actuator ECU | ESP32 #2 (TWAI) | Drives servo/LED from `ActuatorCmd`, goes to a **safe state** on timeout or E2E error | Functional-safety thinking (ISO 26262 ideas) |
| Gateway ECU | ESP32 #3 (TWAI) | Lawicel/SLCAN protocol over USB, so the PC sees a real CAN interface | Protocol implementation, tooling |

## What is implemented
- `dbc/minivehicle.dbc` is the single source of truth for the communication matrix ([docs/can_matrix.md](docs/can_matrix.md)).
- `lib/can_msgs` packs and unpacks signals (Intel byte order, factor/offset, clamping).
- `lib/e2e` adds a CRC-8 SAE J1850 plus a 4-bit alive counter, in the style of AUTOSAR E2E Profile 1.
- `lib/uds` is a UDS server (single-frame ISO-TP) supporting `0x10 0x11 0x14 0x19/01 0x22 0x3E` with negative responses.
- Host-side unit tests (Unity, `pio test -e native`) cover all three libraries, and CI runs them on every push.
- `tools/` has a live DBC-decoded monitor and a UDS tester in Python.

## Status
| Phase | Topic | State |
|---|---|---|
| 0 | Toolchain, shared libraries, 20 host unit tests, CI | ✅ done |
| 1 | First frames: sensor ESP32 → gateway → laptop | ⏳ waiting for transceivers |
| 2 | STM32 Nucleo-F446RE on the bus | ⏳ |
| 3 | E2E checks, timeouts, safe state, DTCs on hardware | ⏳ |
| 4 | UDS diagnostics end to end | ⏳ |
| 5 | Stretch: multi-frame ISO-TP, FreeRTOS, HIL test suite | ⏳ |

Details for each phase are in [docs/roadmap.md](docs/roadmap.md).

## Branches
| Branch | Purpose |
|---|---|
| `main` | Stable firmware, libraries, tools and docs |
| [`testing`](../../tree/testing) | System/HIL test plan (SYS-001…011) and a pytest suite that drives the bus through the gateway ESP32 |
| [`lab-assist`](../../tree/lab-assist) | Hardware bring-up checklist, troubleshooting table and lab log |
| [`teaching`](../../tree/teaching) | 10-module learning path (CAN physical layer to UDS and AUTOSAR), with exercises and interview questions |

## Getting started
```bash
# firmware (PlatformIO: VS Code extension or CLI)
pio test -e native                 # unit tests on your laptop, no hardware needed
pio run -e central_ecu -t upload   # STM32 Nucleo
pio run -e sensor_ecu  -t upload --upload-port /dev/cu.usbserial-XXXX
pio run -e actuator_ecu -t upload --upload-port /dev/cu.usbserial-YYYY
pio run -e gateway_ecu -t upload --upload-port /dev/cu.usbserial-ZZZZ

# PC tools
python3 -m venv .venv && source .venv/bin/activate
pip install -r tools/requirements.txt
python tools/can_monitor.py --port /dev/cu.usbserial-ZZZZ
python tools/uds_tester.py  --port /dev/cu.usbserial-ZZZZ
```

Wiring and the parts list are in [docs/wiring.md](docs/wiring.md), and the plan is in [docs/roadmap.md](docs/roadmap.md).

## Repository layout
```
can-ecu-network/
├── platformio.ini          # one project, 5 environments (4 ECUs + native tests)
├── dbc/minivehicle.dbc     # communication matrix
├── lib/                    # hardware-independent C (unit-tested on the host)
│   ├── can_msgs/           #   signal pack/unpack, CAN IDs
│   ├── e2e/                #   CRC-8 + alive counter protection
│   └── uds/                #   ISO 14229 diagnostic server
├── src/
│   ├── central_ecu/        # STM32 HAL firmware
│   ├── sensor_ecu/         # ESP32
│   ├── actuator_ecu/       # ESP32
│   ├── gateway_ecu/        # ESP32 SLCAN bridge
│   └── common_esp32/       # TWAI driver wrapper shared by the ESP32 nodes
├── test/                   # Unity tests for lib/
├── tools/                  # python-can monitor, UDS tester
└── docs/                   # architecture, CAN matrix, wiring, roadmap
```
