# Hardware bring-up (branch: lab-assist)

Work through this in order and tick each step. If a step fails, note it in `lab/LOG.md` and stop there.
Paste the symptom, a photo or the measured values into a chat, and we can debug it together.

## 0 · Before power-on
- [ ] Both SN65HVD230 modules: VCC = **3.3 V** (not 5 V)
- [ ] With power off, the multimeter shows **≈ 60 Ω** between CAN_H and CAN_L (120 Ω means only one terminator is fitted)
- [ ] ESP32 and Nucleo share a common GND
- [ ] TX → CTX, RX ← CRX (not crossed like UART!)
- [ ] Servo power from Nucleo **5V**, not 3V3

## 1 · Each board alone
- [ ] Nucleo-F446RE: `pio run -e stm32_ecu -t upload` succeeds (ST-LINK found). LD2 blinks fast: Fault mode, because there's no sensor yet. That's expected.
- [ ] ESP32: `pio run -e esp32_node -t upload` succeeds. Write down its serial port: `/dev/cu.usbserial-____`
- [ ] `python tools/can_monitor.py --port <ESP32 port>` opens without errors (a short burst of 0x100 then silence is normal without the Nucleo)

## 2 · Both boards on the bus
- [ ] Monitor shows `0x100 SensorData` every 20 ms and `0x200 EcuStatus` every 100 ms
- [ ] LD2 is steady on, `OperatingMode = Normal`
- [ ] Turning the throttle pot moves the servo from 0° to 180°
- [ ] `--stats`: 0x100 ≈ 20 ms, 0x200 ≈ 100 ms

## 3 · Fault reactions
- [ ] Temperature pot past ~80 °C → LD2 slow blink, `Limp`, servo range halved
- [ ] Pull the CAN_H wire → servo goes to 0° and LD2 blinks fast (the monitor goes quiet: the ESP32 also lost its only partner)
- [ ] Plug it back → Normal again within a moment

## 4 · Diagnostics
- [ ] `python tools/uds_tester.py --port <ESP32 port>` prints SW version 0.2.0
- [ ] After step 3: DTC count shows confirmed DTCs; clearing works

## Troubleshooting quick reference
| Symptom | Most likely cause |
|---|---|
| Nothing on the bus | TX/RX swapped, no common GND, Nucleo not powered, monitor not connected to the ESP32's port |
| Burst of frames, then nothing | No other node ACKs → the Nucleo isn't on the bus (wiring, transceiver power, bit rate) |
| Bus-off / error passive | Wrong termination, different bit rates, a 5 V transceiver |
| Servo jitters or the Nucleo resets | Servo powered from 3V3, or a weak USB port |
| Nucleo upload fails | ST-LINK firmware update (STM32CubeProgrammer), or a missing CN2 jumper |
| Monitor shows garbage at start | ESP32 boot messages on the same USB port; restart the monitor |
