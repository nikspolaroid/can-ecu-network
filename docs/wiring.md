# Wiring and parts

## Parts you still need (about 15–25 €)
| Qty | Part | Why |
|---|---|---|
| 4 | **SN65HVD230** CAN transceiver module (3.3 V) | Neither the ESP32 nor the STM32 has a CAN transceiver on board. Use the 3.3 V type, **not** the 5 V MCP2551/TJA1050. |
| 1 | Twisted-pair wire (an old Ethernet cable works) | CAN_H/CAN_L |
| 2 | 120 Ω resistors | Termination, **only at the two ends** of the bus |
| 2 | 10 kΩ potentiometers | Throttle and simulated temperature (sensor ECU) |
| 1 | SG90 micro servo, plus 1 LED and a 330 Ω resistor | Actuator ECU |
| – | Breadboards, jumper wires, 4 USB cables | |

> ⚠️ Many SN65HVD230 boards already have a 120 Ω resistor (often marked `121`). The whole bus must
> measure **about 60 Ω between CAN_H and CAN_L with power off**. Remove the resistor on the middle nodes
> if you measure about 30 Ω.

## Bus topology (linear, short stubs)
```
[120Ω]─ Sensor ── Central(STM32) ── Actuator ── Gateway ─[120Ω]
         CAN_H ═══════════════════════════════════════ CAN_H
         CAN_L ═══════════════════════════════════════ CAN_L
         GND  ──────────────── common ground ──────────── GND
```

## Pin mapping
| Node | MCU TX → transceiver `CTX` | MCU RX ← transceiver `CRX` | Transceiver power |
|---|---|---|---|
| ESP32 (all 3) | GPIO5 | GPIO4 | 3V3 + GND |
| Nucleo-F446RE | PB9 (Arduino **D14**) | PB8 (Arduino **D15**) | 3V3 + GND |

Other ESP32 I/O:
| Node | Pin | Connected to |
|---|---|---|
| Sensor | GPIO34 | Throttle pot wiper (pot between 3V3 and GND) |
| Sensor | GPIO35 | Temperature pot wiper |
| Actuator | GPIO18 | Servo signal (power the servo from **5V/VIN**, not 3V3) |
| Actuator | GPIO2 | LED (on-board LED on most DevKits) |

## First-light checklist
1. Connect only **2 nodes** first (sensor and gateway) and run `tools/can_monitor.py`. You should see 0x100.
2. If you see nothing: check TX/RX swapped, the shared GND, the termination (about 60 Ω), and the bit rate on both sides.
3. If you get bus-off or error frames: usually the termination or a wrong bit rate. A cheap logic analyser (around 10 €, sigrok/PulseView has a CAN decoder) helps a lot.
