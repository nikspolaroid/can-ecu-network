# Wiring and parts

## Parts you still need (about 10–15 €)
| Qty | Part | Why |
|---|---|---|
| 2 | **SN65HVD230** CAN transceiver module (3.3 V) | Neither the ESP32 nor the Nucleo has a CAN transceiver on board. Use the 3.3 V type, **not** the 5 V MCP2551/TJA1050. |
| 1 | Twisted-pair wire (an old Ethernet cable works) | CAN_H/CAN_L |
| 2 | 10 kΩ potentiometers | Throttle and simulated temperature |
| 1 | SG90 micro servo | Actuator on the Nucleo |
| – | Breadboard, jumper wires, 2 USB cables | |

> ⚠️ With only two nodes, both are bus ends, so **each needs a 120 Ω terminator**. Most SN65HVD230 boards
> already have one (marked `121`). With power off you should measure **about 60 Ω between CAN_H and CAN_L**.

## Bus
```
 ESP32 ── SN65HVD230 [120Ω] ═══ CAN_H / CAN_L (twisted) ═══ [120Ω] SN65HVD230 ── Nucleo-F446RE
   GND ──────────────────────────── common ground ─────────────────────────────── GND
```

## Pin mapping
| Board | MCU TX → transceiver `CTX` | MCU RX ← transceiver `CRX` | Transceiver power |
|---|---|---|---|
| ESP32 | GPIO5 | GPIO4 | 3V3 + GND |
| Nucleo-F446RE | PB9 (Arduino **D14**) | PB8 (Arduino **D15**) | 3V3 + GND |

| Board | Pin | Connected to |
|---|---|---|
| ESP32 | GPIO34 | Throttle pot wiper (pot between 3V3 and GND) |
| ESP32 | GPIO35 | Temperature pot wiper |
| Nucleo | PA6 (Arduino **D12**) | Servo signal (servo power from Nucleo **5V**, servo GND to GND) |
| Nucleo | PA5 / LD2 | On-board green LED, no wiring needed |

## First-light checklist
1. **ESP32 alone, no transceiver:** flash it and run `tools/can_monitor.py`. The monitor should open without errors.
   Expect a short burst of 0x100 frames that then stops: with no other node to ACK them, the ESP32 keeps
   retrying, its TX queue fills up, and it stops queuing new frames. That still proves the SLCAN path works.
2. **Both boards on the bus:** you should see 0x100 every 20 ms and 0x200 every 100 ms, and the servo should follow the pot.
3. **If you see nothing:** check TX/RX swapped, the shared GND, the termination (about 60 Ω) and that the Nucleo is powered.
4. **If you get bus-off or error frames:** usually the termination or a wrong bit rate. A cheap logic analyser
   (around 10 €, sigrok/PulseView has a CAN decoder) helps a lot.
