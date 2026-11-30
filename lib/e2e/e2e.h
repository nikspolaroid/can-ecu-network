/* End-to-end protection for 8-byte CAN frames, in the style of AUTOSAR E2E Profile 1.
 * Byte 0 = CRC-8 SAE J1850, byte 1 bits 0-3 = alive counter.
 * The CRC covers the 16-bit Data ID followed by bytes 1..7, so a frame sent on the wrong ID fails the check. */
#ifndef E2E_H
#define E2E_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    E2E_OK = 0,
    E2E_OK_SOME_LOST,   /* counter jumped by 2..max_delta */
    E2E_REPEATED,       /* same counter as last frame */
    E2E_WRONG_CRC,
    E2E_WRONG_SEQUENCE  /* counter jumped more than max_delta */
} e2e_status_t;

typedef struct {
    uint16_t data_id;
    uint8_t counter;
} e2e_tx_state_t;

typedef struct {
    uint16_t data_id;
    uint8_t max_delta;
    uint8_t last_counter;
    bool initialized;
} e2e_rx_state_t;

uint8_t e2e_crc8_j1850(const uint8_t *data, size_t len);

void e2e_tx_init(e2e_tx_state_t *st, uint16_t data_id);
void e2e_rx_init(e2e_rx_state_t *st, uint16_t data_id, uint8_t max_delta);

/* Writes the counter and CRC into frame[1] (low nibble) and frame[0], then advances the counter. */
void e2e_protect(e2e_tx_state_t *st, uint8_t frame[8]);
e2e_status_t e2e_check(e2e_rx_state_t *st, const uint8_t frame[8]);

static inline bool e2e_is_valid(e2e_status_t s)
{
    return (s == E2E_OK) || (s == E2E_OK_SOME_LOST);
}

#ifdef __cplusplus
}
#endif

#endif /* E2E_H */
