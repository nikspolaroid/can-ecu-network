#include <unity.h>
#include <string.h>

#include "e2e.h"

void setUp(void) {}
void tearDown(void) {}

static void test_crc8_j1850_check_value(void)
{
    const uint8_t msg[] = "123456789";
    TEST_ASSERT_EQUAL_HEX8(0x4B, e2e_crc8_j1850(msg, 9));
}

static void test_protect_then_check_ok(void)
{
    e2e_tx_state_t tx;
    e2e_rx_state_t rx;
    e2e_tx_init(&tx, 0x0100);
    e2e_rx_init(&rx, 0x0100, 2);

    for (int i = 0; i < 40; i++) { /* crosses the counter wrap-around */
        uint8_t f[8] = {0, 0, (uint8_t)i, 1, 2, 3, 4, 5};
        e2e_protect(&tx, f);
        TEST_ASSERT_EQUAL(E2E_OK, e2e_check(&rx, f));
    }
}

static void test_corrupted_byte_detected(void)
{
    e2e_tx_state_t tx;
    e2e_rx_state_t rx;
    e2e_tx_init(&tx, 0x0100);
    e2e_rx_init(&rx, 0x0100, 2);
    uint8_t f[8] = {0, 0, 42, 0, 0, 0, 0, 0};
    e2e_protect(&tx, f);
    f[2] ^= 0x01;
    TEST_ASSERT_EQUAL(E2E_WRONG_CRC, e2e_check(&rx, f));
}

static void test_wrong_data_id_detected(void)
{
    e2e_tx_state_t tx;
    e2e_rx_state_t rx;
    e2e_tx_init(&tx, 0x0100);
    e2e_rx_init(&rx, 0x0200, 2);
    uint8_t f[8] = {0};
    e2e_protect(&tx, f);
    TEST_ASSERT_EQUAL(E2E_WRONG_CRC, e2e_check(&rx, f));
}

static void test_repeated_lost_and_sequence_errors(void)
{
    e2e_tx_state_t tx;
    e2e_rx_state_t rx;
    e2e_tx_init(&tx, 0x0100);
    e2e_rx_init(&rx, 0x0100, 2);
    uint8_t f[8];

    memset(f, 0, sizeof(f));
    e2e_protect(&tx, f);                          /* counter 0 */
    TEST_ASSERT_EQUAL(E2E_OK, e2e_check(&rx, f));
    TEST_ASSERT_EQUAL(E2E_REPEATED, e2e_check(&rx, f));

    memset(f, 0, sizeof(f)); e2e_protect(&tx, f); /* 1: dropped */
    memset(f, 0, sizeof(f)); e2e_protect(&tx, f); /* 2 */
    TEST_ASSERT_EQUAL(E2E_OK_SOME_LOST, e2e_check(&rx, f));

    for (int i = 0; i < 4; i++) {                 /* 3..6 dropped */
        memset(f, 0, sizeof(f)); e2e_protect(&tx, f);
    }
    TEST_ASSERT_EQUAL(E2E_WRONG_SEQUENCE, e2e_check(&rx, f));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc8_j1850_check_value);
    RUN_TEST(test_protect_then_check_ok);
    RUN_TEST(test_corrupted_byte_detected);
    RUN_TEST(test_wrong_data_id_detected);
    RUN_TEST(test_repeated_lost_and_sequence_errors);
    return UNITY_END();
}
