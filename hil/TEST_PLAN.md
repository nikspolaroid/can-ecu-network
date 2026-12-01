# Test plan (branch: testing)

The goal of this branch is a **system test suite** that runs on the laptop and uses the ESP32's SLCAN gateway as the
test interface: inject frames, observe the STM32's reactions, and assert on timing. This is the same pattern a HIL test bench uses.

## Test levels
| Level | Where | Tool | Status |
|---|---|---|---|
| Unit | `test/` (host) | Unity, `pio test -e native` | ✅ 20 tests |
| Integration (no HW) | `hil/` with a `python-can` virtual bus and a simulated ECU | pytest | ⏳ |
| System / HIL | `hil/` against the real STM32 + ESP32 | pytest + SLCAN | ⏳ |

## System test cases
| ID | Requirement | Stimulus | Expected (observed on 0x200 EcuStatus or via UDS) | Pass criterion |
|---|---|---|---|---|
| SYS-001 | 0x100 is sent every 20 ms | observe for 10 s | mean period 20 ms | ±1 ms mean, max 25 ms |
| SYS-002 | 0x200 is sent every 100 ms | observe for 10 s | mean period 100 ms | ±2 ms mean |
| SYS-003 | Servo follows throttle | inject 0x100 with throttle = 50 % | ServoAngle = 90, OperatingMode = Normal | within 200 ms |
| SYS-004 | Sensor timeout → safe state | stop 0x100 | OperatingMode = Fault, ServoAngle = 0, SensorTimeout = 1, DTC 0xC10000 | ≤ 200 ms |
| SYS-005 | Bad CRC rejected | inject 0x100 with a corrupted CRC 3× | E2EFault = 1, DTC 0xC10100, Fault mode | after the 3rd frame |
| SYS-006 | Frozen counter rejected | inject 0x100 with a constant counter | values not applied; timeout follows | — |
| SYS-007 | Over-temperature → limp | inject Temperature = 85 °C, throttle 100 % | OperatingMode = Limp, ServoAngle = 90, DTC 0x010100 | within 200 ms |
| SYS-008 | Recovery | resume valid 0x100 after SYS-004 | OperatingMode = Normal; DTC stays *confirmed*, not *testFailed* | within 200 ms |
| SYS-009 | UDS read SW version | `22 F1 95` | `62 F1 95 00 02 00` | P2 ≤ 50 ms |
| SYS-010 | UDS NRC | `22 DE AD` | `7F 22 31` | — |
| SYS-011 | DTC clear | `14 FF FF FF` while healed | `19 01 08` count = 0 | — |
| SYS-012 | Bus-off recovery | short CAN_H–CAN_L for 1 s | both nodes back on the bus | ≤ 1 s after release |

## Prerequisite: muting the ESP32's own sensor frames
SYS-003…008 inject their own 0x100 frames, so the ESP32 must stop sending its pot-based 0x100 during those tests.
Plan: add a custom SLCAN command on `esp32_node`, for example `M1\r` (mute sensor) / `M0\r` (resume),
and send it from a pytest fixture.

## Next steps
1. Add the `M0`/`M1` mute command to `src/esp32_node/main.cpp`
2. `hil/conftest.py`: a `bus` fixture (slcan, or virtual with `--sim`) and a `wait_for(id, predicate, timeout)` helper
3. Implement SYS-001…SYS-011 as pytest tests and tag them with `@pytest.mark.req("SYS-0xx")`
4. Produce a JUnit XML report and a traceability table (requirement → test → result)
