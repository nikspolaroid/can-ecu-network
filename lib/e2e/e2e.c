#include "e2e.h"

#define CRC8_J1850_POLY 0x1Du
#define CRC8_J1850_INIT 0xFFu
#define CRC8_J1850_XOR  0xFFu

uint8_t e2e_crc8_j1850(const uint8_t *data, size_t len)
{
    uint8_t crc = CRC8_J1850_INIT;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8u; bit++) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ CRC8_J1850_POLY) : (uint8_t)(crc << 1);
        }
    }
    return (uint8_t)(crc ^ CRC8_J1850_XOR);
}

static uint8_t frame_crc(uint16_t data_id, const uint8_t frame[8])
{
    uint8_t buf[9];
    buf[0] = (uint8_t)(data_id & 0xFFu);
    buf[1] = (uint8_t)(data_id >> 8);
    for (size_t i = 1; i < 8u; i++) {
        buf[i + 1u] = frame[i];
    }
    return e2e_crc8_j1850(buf, sizeof(buf));
}

void e2e_tx_init(e2e_tx_state_t *st, uint16_t data_id)
{
    st->data_id = data_id;
    st->counter = 0u;
}

void e2e_rx_init(e2e_rx_state_t *st, uint16_t data_id, uint8_t max_delta)
{
    st->data_id = data_id;
    st->max_delta = max_delta;
    st->last_counter = 0u;
    st->initialized = false;
}

void e2e_protect(e2e_tx_state_t *st, uint8_t frame[8])
{
    frame[1] = (uint8_t)((frame[1] & 0xF0u) | (st->counter & 0x0Fu));
    frame[0] = frame_crc(st->data_id, frame);
    st->counter = (uint8_t)((st->counter + 1u) & 0x0Fu);
}

e2e_status_t e2e_check(e2e_rx_state_t *st, const uint8_t frame[8])
{
    if (frame[0] != frame_crc(st->data_id, frame)) {
        return E2E_WRONG_CRC;
    }

    uint8_t counter = frame[1] & 0x0Fu;
    if (!st->initialized) {
        st->initialized = true;
        st->last_counter = counter;
        return E2E_OK;
    }

    uint8_t delta = (uint8_t)((counter - st->last_counter) & 0x0Fu);
    if (delta == 0u) {
        return E2E_REPEATED;
    }
    st->last_counter = counter;
    if (delta == 1u) {
        return E2E_OK;
    }
    if (delta <= st->max_delta) {
        return E2E_OK_SOME_LOST;
    }
    return E2E_WRONG_SEQUENCE;
}
