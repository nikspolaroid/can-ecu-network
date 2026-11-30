# Hardware bring-up (branch: lab-assist)

Work through this in order and tick each step. If a step fails, note it in `lab/LOG.md` and stop there.
Paste the symptom, a photo or the measured values into a chat, and we can debug it together.

## 0 · Before power-on
- [ ] Each SN65HVD230 module: VCC = **3.3 V** (not 5 V)
- [ ] With power off, the multimeter shows **≈ 60 Ω** between CAN_H and CAN_L on the full bus (120 Ω means only one terminator; ≈ 30–40 Ω means too many)
- [ ] All boards share a common GND
- [ ] TX → CTX, RX ← CRX (not crossed like UART!)

## 1 · Individual boards
- [ ] Nucleo-F446RE: `pio run -e central_ecu -t upload` succeeds (ST-LINK found)
- [ ] ESP32 #1/#2/#3: label them with tape as **SENSOR / ACTUATOR / GATEWAY** and write down their serial ports here:
  - SENSOR: `/dev/cu.usbserial-____`
  - ACTUATOR: `/dev/cu.usbserial-____`
  - GATEWAY: `/dev/cu.usbserial-____`

## 2 · First frames (sensor + gateway only)
- [ ] Flash sensor and gateway
- [ ] `python tools/can_monitor.py --port <GATEWAY>` shows `0x100 SensorData`
- [ ] Turning the throttle pot changes `Throttle_Pct` from 0 to 100

## 3 · Add the Nucleo
- [ ] 0x200 and 0x300 appear
- [ ] `--stats`: 0x100 ≈ 20 ms, 0x200 ≈ 20 ms, 0x300 ≈ 100 ms

## 4 · Add the actuator
- [ ] Servo follows the pot
- [ ] Unplug the sensor's CAN wires → servo goes to 0°, LED blinks, `SensorTimeout = 1`

## 5 · Diagnostics
- [ ] `python tools/uds_tester.py --port <GATEWAY>` prints SW version 0.1.0
- [ ] After step 4's unplug test: DTC count ≥ 1; clearing works

## Troubleshooting quick reference
| Symptom | Most likely cause |
|---|---|
| Nothing on the bus | TX/RX swapped, no common GND, gateway not opened (`O` command) |
| Frames only appear once, then nothing | No other node ACKs → the sender retries forever (need ≥ 2 nodes powered) |
| Bus-off / error passive | Wrong termination, different bit rates, a 5 V transceiver |
| ESP32 resets when the servo moves | Servo powered from 3V3 → use 5V/VIN |
| Nucleo upload fails | ST-LINK firmware update (STM32CubeProgrammer), or a missing CN2 jumper |
