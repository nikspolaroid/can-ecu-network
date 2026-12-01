# Learning path (branch: teaching)

Each module ties a concept to **code in this repo** and ends with an exercise and interview questions.
Write your answers in `learn/notes/` in your own words. Explaining it back is how it sticks.

| # | Module | Read in this repo | Exercise | Interview questions to master |
|---|---|---|---|---|
| 1 | **CAN physical layer**: differential signalling, dominant/recessive, termination | `docs/wiring.md` | Measure the bus resistance, explain why it is 60 Ω | Why twisted pair? What happens without termination? |
| 2 | **CAN frame & arbitration**: SOF, ID, DLC, CRC, ACK, bit stuffing | `src/esp32_node/main.cpp` | Which of 0x100, 0x200 and 0x7E0 wins arbitration? Why? | How does CSMA/CR work? What is an ACK error? |
| 3 | **Bit timing**: time quanta, sample point, SJW | `src/stm32_ecu/main.c` (header comment) | Compute the timing for 250 kbit/s at 16 MHz and 500 kbit/s at 45 MHz | Why 87.5 % sample point in automotive? |
| 4 | **Error handling**: TEC/REC, error passive, bus-off | `src/esp32_node/twai_port.cpp`, `AutoBusOff` in `src/stm32_ecu/main.c` | Provoke bus-off and observe recovery | What are the 5 CAN error types? |
| 5 | **DBC & signals**: Intel/Motorola, factor/offset | `dbc/minivehicle.dbc`, `lib/can_msgs` | Add a new signal end to end (DBC → C → test) | Physical vs raw value? Motorola start bit? |
| 6 | **E2E & safety**: CRC, alive counter, timeouts, safe state | `lib/e2e`, `control_step()` in `src/stm32_ecu/main.c` | Explain each fault an E2E check detects | What is ASIL? What is a safe state? FTTI? |
| 7 | **ISO-TP**: SF/FF/CF/FC, block size, STmin | `lib/uds/uds.c` (`uds_handle_frame`) | Implement multi-frame (roadmap) | Why is flow control needed? |
| 8 | **UDS**: sessions, services, NRCs, DTC status byte | `lib/uds`, `tools/uds_tester.py` | Add service 0x2E WriteDataByIdentifier + tests | Explain 0x10/0x22/0x19/0x27; what is NRC 0x78? |
| 9 | **Embedded C practice**: volatile, ISR vs polling, fixed-rate scheduling | all `src/*/main.*` | Move central RX to an interrupt + ring buffer | Why `(int32_t)(now - next) >= 0`? |
| 10 | **AUTOSAR big picture**: Com, PduR, CanIf, Dcm, Dem | map our libs onto the AUTOSAR layers | Draw the mapping | Classic vs Adaptive AUTOSAR? |

## How we work
Start a session with *"teach me module N"*. You'll get a short explanation, then questions (no answers until you try),
then a hands-on change in this repo that you make yourself.
