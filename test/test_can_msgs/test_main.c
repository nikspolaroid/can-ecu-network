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

static void test_ecu_status_roundtrip(void)
{
    ecu_status_t in = {.mode = OP_MODE_LIMP, .servo_angle_deg = 90, .sensor_timeout = false,
                       .e2e_fault = true, .over_temp = true, .active_dtc_count = 2, .uptime_s = 300};
    ecu_status_t out;
    uint8_t d[8] = {0};
    pack_ecu_status(&in, d);

    TEST_ASSERT_EQUAL_HEX8(0x02, d[0]);
    TEST_ASSERT_EQUAL_HEX8(90, d[1]);
    TEST_ASSERT_EQUAL_HEX8(0x06, d[2]);
    TEST_ASSERT_EQUAL_HEX8(0x2C, d[4]); /* 300 = 0x012C little endian */
    TEST_ASSERT_EQUAL_HEX8(0x01, d[5]);

    unpack_ecu_status(d, &out);
    TEST_ASSERT_EQUAL(OP_MODE_LIMP, out.mode);
    TEST_ASSERT_FALSE(out.sensor_timeout);
    TEST_ASSERT_TRUE(out.e2e_fault);
    TEST_ASSERT_TRUE(out.over_temp);
    TEST_ASSERT_EQUAL_UINT8(2, out.active_dtc_count);
    TEST_ASSERT_EQUAL_UINT16(300, out.uptime_s);
}

static void test_ecu_status_clamps_servo(void)
{
    ecu_status_t in = {.mode = OP_MODE_NORMAL, .servo_angle_deg = 250};
    uint8_t d[8] = {0};
    pack_ecu_status(&in, d);
    TEST_ASSERT_EQUAL_UINT8(180, d[1]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sensor_data_roundtrip);
    RUN_TEST(test_sensor_data_raw_layout_matches_dbc);
    RUN_TEST(test_sensor_data_clamps);
    RUN_TEST(test_ecu_status_roundtrip);
    RUN_TEST(test_ecu_status_clamps_servo);
    return UNITY_END();
}
