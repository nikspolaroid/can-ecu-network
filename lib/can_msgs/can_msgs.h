/* CAN message definitions and signal packing. Mirrors dbc/minivehicle.dbc. */
#ifndef CAN_MSGS_H
#define CAN_MSGS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CAN_ID_SENSOR_DATA     0x100u
#define CAN_ID_ACTUATOR_CMD    0x200u
#define CAN_ID_ACTUATOR_STATUS 0x210u
#define CAN_ID_CENTRAL_STATUS  0x300u
#define CAN_ID_UDS_REQUEST     0x7E0u
#define CAN_ID_UDS_RESPONSE    0x7E8u

/* E2E Data IDs (by convention equal to the CAN ID) */
#define E2E_DATA_ID_SENSOR_DATA     0x0100u
#define E2E_DATA_ID_ACTUATOR_CMD    0x0200u
#define E2E_DATA_ID_ACTUATOR_STATUS 0x0210u

#define CYCLE_SENSOR_DATA_MS     20u
#define CYCLE_ACTUATOR_CMD_MS    20u
#define CYCLE_ACTUATOR_STATUS_MS 50u
#define CYCLE_CENTRAL_STATUS_MS  100u
#define RX_TIMEOUT_MS            100u

typedef enum {
    OP_MODE_OFF = 0,
    OP_MODE_NORMAL = 1,
    OP_MODE_LIMP = 2,
    OP_MODE_FAULT = 3
} op_mode_t;

/* Physical values. Bytes 0-1 of protected frames (CRC, counter) are filled by lib/e2e. */
typedef struct {
    uint8_t throttle_pct;   /* 0..100 % */
    float temperature_c;    /* -40..87.5 degC, 0.5 resolution */
    float speed_kmh;        /* 0..655.35 km/h */
} sensor_data_t;

typedef struct {
    uint8_t servo_angle_deg;    /* 0..180 */
    uint8_t led_brightness_pct; /* 0..100 */
    op_mode_t mode;
} actuator_cmd_t;

typedef struct {
    uint8_t servo_angle_deg;
    bool fault_timeout;
    bool fault_e2e;
    bool safe_state;
} actuator_status_t;

typedef struct {
    uint8_t active_dtc_count;
    bool sensor_timeout;
    bool over_temp;
    uint16_t uptime_s;
} central_status_t;

/* pack_* writes the signal bytes and leaves bytes 0-1 untouched for E2E. Out-of-range values are clamped. */
void pack_sensor_data(const sensor_data_t *msg, uint8_t data[8]);
void unpack_sensor_data(const uint8_t data[8], sensor_data_t *msg);

void pack_actuator_cmd(const actuator_cmd_t *msg, uint8_t data[8]);
void unpack_actuator_cmd(const uint8_t data[8], actuator_cmd_t *msg);

void pack_actuator_status(const actuator_status_t *msg, uint8_t data[8]);
void unpack_actuator_status(const uint8_t data[8], actuator_status_t *msg);

void pack_central_status(const central_status_t *msg, uint8_t data[8]);

#ifdef __cplusplus
}
#endif

#endif /* CAN_MSGS_H */
