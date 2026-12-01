# CAN communication matrix

Bus: classic CAN 2.0A (11-bit IDs), **500 kbit/s**, sample point 87.5 %. Byte order is Intel (little endian).
Source of truth: [`dbc/minivehicle.dbc`](../dbc/minivehicle.dbc). If this table and the DBC disagree, the DBC is correct.

| ID | Name | Tx | Rx | Cycle | E2E | Timeout (Rx) |
|---|---|---|---|---|---|---|
| 0x100 | SensorData | ESP32 | STM32 | 20 ms | yes, Data ID 0x0100 | 100 ms, then DTC 0xC10000 and safe state |
| 0x200 | EcuStatus | STM32 | ESP32 → laptop | 100 ms | no | none |
| 0x7E0 | UDS_Request | laptop via ESP32 | STM32 | on event | no | none |
| 0x7E8 | UDS_Response | STM32 | laptop via ESP32 | on event | no | none |

## E2E layout (0x100)
| Byte | Content |
|---|---|
| 0 | CRC-8 SAE J1850 (poly 0x1D, init 0xFF, xor-out 0xFF) over `DataID_lo, DataID_hi, byte1..byte7` |
| 1 (bits 0-3) | Alive counter, 0..15, incremented on each transmit |

The receiver checks the CRC first and then the counter delta: 0 means *repeated*, 1 means *OK*,
2..max_delta means *OK, some frames lost*, and anything larger is a *wrong sequence*.

## Diagnostics (UDS on the STM32)
| Service | Supported | Notes |
|---|---|---|
| 0x10 DiagnosticSessionControl | 0x01 default, 0x03 extended | Responds with P2=50 ms, P2*=5000 ms |
| 0x11 ECUReset | 0x01 hardReset | |
| 0x14 ClearDiagnosticInformation | group 0xFFFFFF | |
| 0x19 ReadDTCInformation | 0x01 reportNumberOfDTCByStatusMask | 0x02 needs multi-frame ISO-TP (roadmap) |
| 0x22 ReadDataByIdentifier | see the DIDs below | one DID per request |
| 0x3E TesterPresent | 0x00 | suppressPosRsp bit supported |

| DID | Content | Length |
|---|---|---|
| 0x0100 | Throttle % | 1 |
| 0x0101 | Temperature raw (0.5 °C/bit, -40 °C offset) | 1 |
| 0x0102 | Speed raw (0.01 km/h/bit) | 2 |
| 0x0200 | Servo angle (deg) | 1 |
| 0xF195 | Software version (major, minor, patch) | 3 |

| DTC | Meaning |
|---|---|
| 0xC10000 | Lost communication with the ESP32 sensor (timeout on 0x100) |
| 0xC10100 | E2E failure on 0x100 |
| 0x010100 | Over-temperature (> 80 °C) |
