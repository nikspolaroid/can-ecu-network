/* Minimal UDS (ISO 14229-1) server over ISO-TP single frames (ISO 15765-2).
 * Hardware independent: feed it the 8-byte CAN payload of 0x7E0 and send what it returns on 0x7E8. */
#ifndef UDS_H
#define UDS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Service IDs */
#define UDS_SID_SESSION_CONTROL 0x10u
#define UDS_SID_ECU_RESET       0x11u
#define UDS_SID_CLEAR_DTC       0x14u
#define UDS_SID_READ_DTC        0x19u
#define UDS_SID_READ_DID        0x22u
#define UDS_SID_TESTER_PRESENT  0x3Eu
#define UDS_NEGATIVE_RESPONSE   0x7Fu

/* Negative response codes */
#define UDS_NRC_SERVICE_NOT_SUPPORTED     0x11u
#define UDS_NRC_SUBFUNC_NOT_SUPPORTED     0x12u
#define UDS_NRC_INCORRECT_LENGTH          0x13u
#define UDS_NRC_RESPONSE_TOO_LONG         0x14u
#define UDS_NRC_REQUEST_OUT_OF_RANGE      0x31u

#define UDS_SESSION_DEFAULT  0x01u
#define UDS_SESSION_EXTENDED 0x03u

/* DTC status bits (ISO 14229-1 D.2) */
#define UDS_DTC_TEST_FAILED 0x01u
#define UDS_DTC_CONFIRMED   0x08u
#define UDS_DTC_AVAILABILITY_MASK (UDS_DTC_TEST_FAILED | UDS_DTC_CONFIRMED)

#define UDS_MAX_DTC 8u
#define UDS_PADDING 0xCCu

typedef struct {
    uint32_t code;  /* 24-bit DTC */
    uint8_t status;
} uds_dtc_t;

/* Copies the DID value into buf and returns its length, or -1 if the DID is unknown. */
typedef int (*uds_read_did_fn)(uint16_t did, uint8_t *buf, uint8_t max_len);

typedef struct {
    uint8_t session;
    bool reset_requested;
    uds_read_did_fn read_did;
    uds_dtc_t dtcs[UDS_MAX_DTC];
    uint8_t dtc_count;
} uds_server_t;

void uds_init(uds_server_t *srv, uds_read_did_fn read_did);

/* active=true sets testFailed and confirmed. active=false clears testFailed only (confirmed stays until 0x14). */
void uds_report_dtc(uds_server_t *srv, uint32_t code, bool active);
uint8_t uds_count_dtc(const uds_server_t *srv, uint8_t status_mask);

/* Returns true if tx[0..7] holds a response frame to send. */
bool uds_handle_frame(uds_server_t *srv, const uint8_t *rx, uint8_t rx_dlc, uint8_t tx[8]);

#ifdef __cplusplus
}
#endif

#endif /* UDS_H */
