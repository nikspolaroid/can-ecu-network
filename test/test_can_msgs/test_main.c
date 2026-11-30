#include <unity.h>

#include "can_msgs.h"

void setUp(void) {}
void tearDown(void) {}

static void test_sensor_data_roundtrip(void)
{
    sensor_data_t in = {.throttle_pct = 73, .temperature_c = 21.5f, .speed_kmh = 123.45f};
    sensor_data_t out;
    uint8_t d[8] = {0};
    pack_sensor_data(&in, d);
    unpack_sensor_data(d, &out);

    TEST_ASSERT_EQUAL_UINT8(73, out.throttle_pct);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 21.5f, out.temperature_c);
    TEST_ASSERT_FLOAT_WITHIN(0.006f, 123.45f, out.speed_kmh);
}

static void test_sensor_data_raw_layout_matches_dbc(void)
{
    sensor_data_t in = {.throttle_pct = 100, .temperature_c = 0.0f, .speed_kmh = 2.56f};
    uint8_t d[8] = {0xAA, 0xBB, 0, 0, 0, 0, 0, 0};
    pack_sensor_data(&in, d);

    TEST_ASSERT_EQUAL_HEX8(0xAA, d[0]); /* E2E bytes untouched */
    TEST_ASSERT_EQUAL_HEX8(0xBB, d[1]);
    TEST_ASSERT_EQUAL_HEX8(100, d[2]);
    TEST_ASSERT_EQUAL_HEX8(80, d[3]);   /* (0 + 40) / 0.5 */
    TEST_ASSERT_EQUAL_HEX8(0x00, d[4]); /* 256 little endian */
    TEST_ASSERT_EQUAL_HEX8(0x01, d[5]);
}

static void test_sensor_data_clamps(void)
{
    sensor_data_t in = {.throttle_pct = 250, .temperature_c = -100.0f, .speed_kmh = 9999.0f};
    uint8_t d[8] = {0};
    pack_sensor_data(&in, d);
    TEST_ASSERT_EQUAL_UINT8(100, d[2]);
    TEST_ASSERT_EQUAL_UINT8(0, d[3]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, d[4]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, d[5]);

    in.temperature_c = 200.0f;
    pack_sensor_data(&in, d);
    TEST_ASSERT_EQUAL_UINT8(255, d[3]);
}

static void test_actuator_cmd_roundtrip_and_clamp(void)
{
    actuator_cmd_t in = {.servo_angle_deg = 200, .led_brightness_pct = 55, .mode = OP_MODE_LIMP};
    actuator_cmd_t out;
    uint8_t d[8] = {0};
    pack_actuator_cmd(&in, d);
    unpack_actuator_cmd(d, &out);
    TEST_ASSERT_EQUAL_UINT8(180, out.servo_angle_deg);
    TEST_ASSERT_EQUAL_UINT8(55, out.led_brightness_pct);
    TEST_ASSERT_EQUAL(OP_MODE_LIMP, out.mode);
}

static void test_actuator_status_flags(void)
{
    actuator_status_t in = {.servo_angle_deg = 90, .fault_timeout = true, .fault_e2e = false, .safe_state = true};
    actuator_status_t out;
    uint8_t d[8] = {0};
    pack_actuator_status(&in, d);
    TEST_ASSERT_EQUAL_HEX8(0x05, d[3]);
    unpack_actuator_status(d, &out);
    TEST_ASSERT_TRUE(out.fault_timeout);
    TEST_ASSERT_FALSE(out.fault_e2e);
    TEST_ASSERT_TRUE(out.safe_state);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sensor_data_roundtrip);
    RUN_TEST(test_sensor_data_raw_layout_matches_dbc);
    RUN_TEST(test_sensor_data_clamps);
    RUN_TEST(test_actuator_cmd_roundtrip_and_clamp);
    RUN_TEST(test_actuator_status_flags);
    return UNITY_END();
}
