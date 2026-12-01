/* CAN message definitions and signal packing. Mirrors dbc/minivehicle.dbc. */
#ifndef CAN_MSGS_H
#define CAN_MSGS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CAN_ID_SENSOR_DATA  0x100u  /* ESP32 -> STM32, E2E protected */
#define CAN_ID_ECU_STATUS   0x200u  /* STM32 -> bus */
#define CAN_ID_UDS_REQUEST  0x7E0u  /* tester -> STM32 */
#define CAN_ID_UDS_RESPONSE 0x7E8u  /* STM32 -> tester */

#define E2E_DATA_ID_SENSOR_DATA 0x0100u

#define CYCLE_SENSOR_DATA_MS 20u
#define CYCLE_ECU_STATUS_MS  100u
#define RX_TIMEOUT_MS        100u

typedef enum {
    OP_MODE_OFF = 0,
    OP_MODE_NORMAL = 1,
    OP_MODE_LIMP = 2,
    OP_MODE_FAULT = 3
} op_mode_t;

/* Bytes 0-1 of SensorData (CRC, counter) are filled by lib/e2e. */
typedef struct {
    uint8_t throttle_pct;   /* 0..100 % */
    float temperature_c;    /* -40..87.5 degC, 0.5 resolution */
    float speed_kmh;        /* 0..655.35 km/h */
} sensor_data_t;

typedef struct {
    op_mode_t mode;
    uint8_t servo_angle_deg;  /* 0..180 */
    bool sensor_timeout;
    bool e2e_fault;
    bool over_temp;
    uint8_t active_dtc_count;
    uint16_t uptime_s;
} ecu_status_t;

/* pack_sensor_data leaves bytes 0-1 untouched for E2E. Out-of-range values are clamped. */
void pack_sensor_data(const sensor_data_t *msg, uint8_t data[8]);
void unpack_sensor_data(const uint8_t data[8], sensor_data_t *msg);

void pack_ecu_status(const ecu_status_t *msg, uint8_t data[8]);
void unpack_ecu_status(const uint8_t data[8], ecu_status_t *msg);

#ifdef __cplusplus
}
#endif

#endif /* CAN_MSGS_H */
