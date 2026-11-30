#include <unity.h>
#include <string.h>

#include "uds.h"

static uds_server_t srv;
static uint8_t tx[8];

static int fake_did(uint16_t did, uint8_t *buf, uint8_t max_len)
{
    if (did == 0xF195u && max_len >= 3u) {
        buf[0] = 1; buf[1] = 2; buf[2] = 3;
        return 3;
    }
    if (did == 0x1234u) {
        return 6; /* too long for a single frame */
    }
    return -1;
}

void setUp(void)
{
    uds_init(&srv, fake_did);
    memset(tx, 0, sizeof(tx));
}
void tearDown(void) {}

static bool req(const uint8_t *payload, uint8_t len)
{
    uint8_t rx[8];
    memset(rx, 0xCC, sizeof(rx));
    rx[0] = len;
    memcpy(&rx[1], payload, len);
    return uds_handle_frame(&srv, rx, 8, tx);
}

static void test_tester_present(void)
{
    const uint8_t r[] = {0x3E, 0x00};
    TEST_ASSERT_TRUE(req(r, 2));
    const uint8_t exp[] = {0x02, 0x7E, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, tx, 8);
}

static void test_tester_present_suppressed(void)
{
    const uint8_t r[] = {0x3E, 0x80};
    TEST_ASSERT_FALSE(req(r, 2));
}

static void test_unknown_service_nrc_11(void)
{
    const uint8_t r[] = {0x31, 0x01, 0xFF, 0x00};
    TEST_ASSERT_TRUE(req(r, 4));
    const uint8_t exp[] = {0x03, 0x7F, 0x31, 0x11};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, tx, 4);
}

static void test_session_control_extended(void)
{
    const uint8_t r[] = {0x10, 0x03};
    TEST_ASSERT_TRUE(req(r, 2));
    const uint8_t exp[] = {0x06, 0x50, 0x03, 0x00, 0x32, 0x01, 0xF4};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, tx, 7);
    TEST_ASSERT_EQUAL_UINT8(UDS_SESSION_EXTENDED, srv.session);
}

static void test_read_did(void)
{
    const uint8_t r[] = {0x22, 0xF1, 0x95};
    TEST_ASSERT_TRUE(req(r, 3));
    const uint8_t exp[] = {0x06, 0x62, 0xF1, 0x95, 0x01, 0x02, 0x03};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, tx, 7);
}

static void test_read_did_unknown_nrc_31_and_too_long_nrc_14(void)
{
    const uint8_t unknown[] = {0x22, 0xAB, 0xCD};
    TEST_ASSERT_TRUE(req(unknown, 3));
    TEST_ASSERT_EQUAL_HEX8(0x31, tx[3]);

    const uint8_t long_did[] = {0x22, 0x12, 0x34};
    TEST_ASSERT_TRUE(req(long_did, 3));
    TEST_ASSERT_EQUAL_HEX8(0x14, tx[3]);
}

static void test_wrong_length_nrc_13(void)
{
    const uint8_t r[] = {0x22, 0xF1};
    TEST_ASSERT_TRUE(req(r, 2));
    const uint8_t exp[] = {0x03, 0x7F, 0x22, 0x13};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, tx, 4);
}

static void test_dtc_lifecycle(void)
{
    uds_report_dtc(&srv, 0xC10000u, true);
    uds_report_dtc(&srv, 0x010100u, true);
    uds_report_dtc(&srv, 0x010100u, false); /* healed: confirmed only */

    const uint8_t count_failed[] = {0x19, 0x01, UDS_DTC_TEST_FAILED};
    TEST_ASSERT_TRUE(req(count_failed, 3));
    TEST_ASSERT_EQUAL_HEX8(0x59, tx[1]);
    TEST_ASSERT_EQUAL_UINT8(1, tx[6]);

    const uint8_t count_confirmed[] = {0x19, 0x01, UDS_DTC_CONFIRMED};
    TEST_ASSERT_TRUE(req(count_confirmed, 3));
    TEST_ASSERT_EQUAL_UINT8(2, tx[6]);

    const uint8_t clear[] = {0x14, 0xFF, 0xFF, 0xFF};
    TEST_ASSERT_TRUE(req(clear, 4));
    TEST_ASSERT_EQUAL_HEX8(0x54, tx[1]);
    TEST_ASSERT_EQUAL_UINT8(0, uds_count_dtc(&srv, 0xFF));
}

static void test_ecu_reset_sets_flag(void)
{
    const uint8_t r[] = {0x11, 0x01};
    TEST_ASSERT_TRUE(req(r, 2));
    TEST_ASSERT_EQUAL_HEX8(0x51, tx[1]);
    TEST_ASSERT_TRUE(srv.reset_requested);
}

static void test_multiframe_pci_ignored(void)
{
    uint8_t rx[8] = {0x10, 0x14, 0x22, 0xF1, 0x90, 0, 0, 0}; /* First Frame */
    TEST_ASSERT_FALSE(uds_handle_frame(&srv, rx, 8, tx));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_tester_present);
    RUN_TEST(test_tester_present_suppressed);
    RUN_TEST(test_unknown_service_nrc_11);
    RUN_TEST(test_session_control_extended);
    RUN_TEST(test_read_did);
    RUN_TEST(test_read_did_unknown_nrc_31_and_too_long_nrc_14);
    RUN_TEST(test_wrong_length_nrc_13);
    RUN_TEST(test_dtc_lifecycle);
    RUN_TEST(test_ecu_reset_sets_flag);
    RUN_TEST(test_multiframe_pci_ignored);
    return UNITY_END();
}
