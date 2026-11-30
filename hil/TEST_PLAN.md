# Test plan (branch: testing)

The goal of this branch is a **system test suite** that uses the gateway ESP32 (SLCAN) as the test interface:
inject frames, observe reactions, and assert on timing. This is the same pattern a HIL test bench uses.

## Test levels
| Level | Where | Tool | Status |
|---|---|---|---|
| Unit | `test/` (host) | Unity, `pio test -e native` | ✅ 20 tests |
| Integration (no HW) | `hil/` with `python-can` virtual bus + simulated ECUs | pytest | ⏳ |
| System / HIL | `hil/` against real boards | pytest + gateway SLCAN | ⏳ |

## System test cases
| ID | Requirement | Stimulus | Expected | Pass criterion |
|---|---|---|---|---|
| SYS-001 | 0x100 is sent every 20 ms | observe for 10 s | mean period 20 ms | ±1 ms mean, max 25 ms |
| SYS-002 | 0x200 follows throttle | inject 0x100 with throttle = 50 % (sensor unplugged) | ServoAngle_Req = 90 | within 2 cycles |
| SYS-003 | Sensor timeout → fault | stop 0x100 | OperatingMode = Fault, DTC 0xC10000 active | ≤ 120 ms |
| SYS-004 | Bad CRC rejected | inject 0x100 with a corrupted CRC 3× | DTC 0xC10100, Fault mode | after the 3rd frame |
| SYS-005 | Frozen counter rejected | inject 0x100 with a constant counter | values not applied | — |
| SYS-006 | Over-temperature → limp | inject Temperature = 85 °C | OperatingMode = Limp, DTC 0x010100 | within 2 cycles |
| SYS-007 | Actuator safe state | stop 0x200 | ActuatorStatus.SafeState = 1, Fault_Timeout = 1 | ≤ 150 ms |
| SYS-008 | UDS read SW version | `22 F1 95` | `62 F1 95 00 01 00` | P2 ≤ 50 ms |
| SYS-009 | UDS NRC | `22 DE AD` | `7F 22 31` | — |
| SYS-010 | DTC clear | `14 FF FF FF` while the fault is healed | DTC count 0 | — |
| SYS-011 | Bus-off recovery | short CAN_H–CAN_L for 1 s | all nodes back on the bus | ≤ 1 s after release |

## Next steps
1. `hil/conftest.py`: a `bus` fixture (slcan, or virtual with `--sim`) and a `wait_for(id, predicate, timeout)` helper
2. Implement SYS-001…SYS-010 as pytest tests and tag them with `@pytest.mark.req("SYS-00x")`
3. Produce a JUnit XML report and a traceability table (requirement → test → result)
