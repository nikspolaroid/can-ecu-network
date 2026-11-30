#include "can_msgs.h"

static uint32_t scale_clamp(float phys, float factor, float offset, uint32_t raw_max)
{
    float raw = (phys - offset) / factor;
    if (raw <= 0.0f) {
        return 0u;
    }
    raw += 0.5f; /* round to nearest */
    if (raw >= (float)raw_max) {
        return raw_max;
    }
    return (uint32_t)raw;
}

static uint8_t clamp_u8(uint8_t v, uint8_t max)
{
    return (v > max) ? max : v;
}

void pack_sensor_data(const sensor_data_t *msg, uint8_t data[8])
{
    uint32_t speed_raw = scale_clamp(msg->speed_kmh, 0.01f, 0.0f, 0xFFFFu);
    data[2] = clamp_u8(msg->throttle_pct, 100u);
    data[3] = (uint8_t)scale_clamp(msg->temperature_c, 0.5f, -40.0f, 0xFFu);
    data[4] = (uint8_t)(speed_raw & 0xFFu);
    data[5] = (uint8_t)(speed_raw >> 8);
    data[6] = 0u;
    data[7] = 0u;
}

void unpack_sensor_data(const uint8_t data[8], sensor_data_t *msg)
{
    uint16_t speed_raw = (uint16_t)(data[4] | ((uint16_t)data[5] << 8));
    msg->throttle_pct = data[2];
    msg->temperature_c = (float)data[3] * 0.5f - 40.0f;
    msg->speed_kmh = (float)speed_raw * 0.01f;
}

void pack_actuator_cmd(const actuator_cmd_t *msg, uint8_t data[8])
{
    data[2] = clamp_u8(msg->servo_angle_deg, 180u);
    data[3] = clamp_u8(msg->led_brightness_pct, 100u);
    data[4] = (uint8_t)((uint8_t)msg->mode & 0x03u);
    data[5] = 0u;
    data[6] = 0u;
    data[7] = 0u;
}

void unpack_actuator_cmd(const uint8_t data[8], actuator_cmd_t *msg)
{
    msg->servo_angle_deg = data[2];
    msg->led_brightness_pct = data[3];
    msg->mode = (op_mode_t)(data[4] & 0x03u);
}

void pack_actuator_status(const actuator_status_t *msg, uint8_t data[8])
{
    data[2] = clamp_u8(msg->servo_angle_deg, 180u);
    data[3] = (uint8_t)((msg->fault_timeout ? 0x01u : 0u) |
                        (msg->fault_e2e ? 0x02u : 0u) |
                        (msg->safe_state ? 0x04u : 0u));
    data[4] = 0u;
    data[5] = 0u;
    data[6] = 0u;
    data[7] = 0u;
}

void unpack_actuator_status(const uint8_t data[8], actuator_status_t *msg)
{
    msg->servo_angle_deg = data[2];
    msg->fault_timeout = (data[3] & 0x01u) != 0u;
    msg->fault_e2e = (data[3] & 0x02u) != 0u;
    msg->safe_state = (data[3] & 0x04u) != 0u;
}

void pack_central_status(const central_status_t *msg, uint8_t data[8])
{
    data[0] = msg->active_dtc_count;
    data[1] = (uint8_t)((msg->sensor_timeout ? 0x01u : 0u) | (msg->over_temp ? 0x02u : 0u));
    data[2] = (uint8_t)(msg->uptime_s & 0xFFu);
    data[3] = (uint8_t)(msg->uptime_s >> 8);
    data[4] = 0u;
    data[5] = 0u;
    data[6] = 0u;
    data[7] = 0u;
}
