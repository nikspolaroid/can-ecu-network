#include "uds.h"

#include <string.h>

#define SUPPRESS_POS_RSP 0x80u
#define SF_MAX_LEN 7u

typedef struct {
    uint8_t data[SF_MAX_LEN];
    uint8_t len;
} resp_t;

static void negative(resp_t *r, uint8_t sid, uint8_t nrc)
{
    r->data[0] = UDS_NEGATIVE_RESPONSE;
    r->data[1] = sid;
    r->data[2] = nrc;
    r->len = 3u;
}

void uds_init(uds_server_t *srv, uds_read_did_fn read_did)
{
    memset(srv, 0, sizeof(*srv));
    srv->session = UDS_SESSION_DEFAULT;
    srv->read_did = read_did;
}

void uds_report_dtc(uds_server_t *srv, uint32_t code, bool active)
{
    code &= 0xFFFFFFu;
    for (uint8_t i = 0; i < srv->dtc_count; i++) {
        if (srv->dtcs[i].code == code) {
            if (active) {
                srv->dtcs[i].status |= (UDS_DTC_TEST_FAILED | UDS_DTC_CONFIRMED);
            } else {
                srv->dtcs[i].status &= (uint8_t)~UDS_DTC_TEST_FAILED;
            }
            return;
        }
    }
    if (active && (srv->dtc_count < UDS_MAX_DTC)) {
        srv->dtcs[srv->dtc_count].code = code;
        srv->dtcs[srv->dtc_count].status = UDS_DTC_TEST_FAILED | UDS_DTC_CONFIRMED;
        srv->dtc_count++;
    }
}

uint8_t uds_count_dtc(const uds_server_t *srv, uint8_t status_mask)
{
    uint8_t n = 0u;
    for (uint8_t i = 0; i < srv->dtc_count; i++) {
        if ((srv->dtcs[i].status & status_mask) != 0u) {
            n++;
        }
    }
    return n;
}

/* Each handler fills r and returns false if the positive response is suppressed. */
static bool svc_session(uds_server_t *srv, const uint8_t *req, uint8_t len, resp_t *r)
{
    if (len != 2u) {
        negative(r, req[0], UDS_NRC_INCORRECT_LENGTH);
        return true;
    }
    uint8_t sub = req[1] & (uint8_t)~SUPPRESS_POS_RSP;
    if ((sub != UDS_SESSION_DEFAULT) && (sub != UDS_SESSION_EXTENDED)) {
        negative(r, req[0], UDS_NRC_SUBFUNC_NOT_SUPPORTED);
        return true;
    }
    srv->session = sub;
    /* P2 = 50 ms, P2* = 5000 ms (in 10 ms units: 500 = 0x01F4) */
    const uint8_t pos[] = {0x50u, sub, 0x00u, 0x32u, 0x01u, 0xF4u};
    memcpy(r->data, pos, sizeof(pos));
    r->len = sizeof(pos);
    return (req[1] & SUPPRESS_POS_RSP) == 0u;
}

static bool svc_reset(uds_server_t *srv, const uint8_t *req, uint8_t len, resp_t *r)
{
    if (len != 2u) {
        negative(r, req[0], UDS_NRC_INCORRECT_LENGTH);
        return true;
    }
    uint8_t sub = req[1] & (uint8_t)~SUPPRESS_POS_RSP;
    if (sub != 0x01u) {
        negative(r, req[0], UDS_NRC_SUBFUNC_NOT_SUPPORTED);
        return true;
    }
    srv->reset_requested = true;
    r->data[0] = 0x51u;
    r->data[1] = sub;
    r->len = 2u;
    return (req[1] & SUPPRESS_POS_RSP) == 0u;
}

static bool svc_clear_dtc(uds_server_t *srv, const uint8_t *req, uint8_t len, resp_t *r)
{
    if (len != 4u) {
        negative(r, req[0], UDS_NRC_INCORRECT_LENGTH);
        return true;
    }
    uint32_t group = ((uint32_t)req[1] << 16) | ((uint32_t)req[2] << 8) | req[3];
    if (group != 0xFFFFFFu) {
        negative(r, req[0], UDS_NRC_REQUEST_OUT_OF_RANGE);
        return true;
    }
    srv->dtc_count = 0u;
    r->data[0] = 0x54u;
    r->len = 1u;
    return true;
}

static bool svc_read_dtc(const uds_server_t *srv, const uint8_t *req, uint8_t len, resp_t *r)
{
    if (len < 2u) {
        negative(r, req[0], UDS_NRC_INCORRECT_LENGTH);
        return true;
    }
    uint8_t sub = req[1] & (uint8_t)~SUPPRESS_POS_RSP;
    if (sub != 0x01u) { /* reportNumberOfDTCByStatusMask only, for now */
        negative(r, req[0], UDS_NRC_SUBFUNC_NOT_SUPPORTED);
        return true;
    }
    if (len != 3u) {
        negative(r, req[0], UDS_NRC_INCORRECT_LENGTH);
        return true;
    }
    uint8_t count = uds_count_dtc(srv, req[2]);
    const uint8_t pos[] = {0x59u, 0x01u, UDS_DTC_AVAILABILITY_MASK, 0x01u /* ISO14229-1 format */, 0x00u, count};
    memcpy(r->data, pos, sizeof(pos));
    r->len = sizeof(pos);
    return (req[1] & SUPPRESS_POS_RSP) == 0u;
}

static bool svc_read_did(uds_server_t *srv, const uint8_t *req, uint8_t len, resp_t *r)
{
    if (len != 3u) {
        negative(r, req[0], UDS_NRC_INCORRECT_LENGTH);
        return true;
    }
    uint16_t did = (uint16_t)(((uint16_t)req[1] << 8) | req[2]);
    uint8_t value[SF_MAX_LEN];
    int n = (srv->read_did != NULL) ? srv->read_did(did, value, sizeof(value)) : -1;
    if (n < 0) {
        negative(r, req[0], UDS_NRC_REQUEST_OUT_OF_RANGE);
        return true;
    }
    if ((uint8_t)n > (SF_MAX_LEN - 3u)) {
        negative(r, req[0], UDS_NRC_RESPONSE_TOO_LONG); /* needs multi-frame ISO-TP */
        return true;
    }
    r->data[0] = 0x62u;
    r->data[1] = req[1];
    r->data[2] = req[2];
    memcpy(&r->data[3], value, (size_t)n);
    r->len = (uint8_t)(3 + n);
    return true;
}

static bool svc_tester_present(const uint8_t *req, uint8_t len, resp_t *r)
{
    if (len != 2u) {
        negative(r, req[0], UDS_NRC_INCORRECT_LENGTH);
        return true;
    }
    if ((req[1] & (uint8_t)~SUPPRESS_POS_RSP) != 0x00u) {
        negative(r, req[0], UDS_NRC_SUBFUNC_NOT_SUPPORTED);
        return true;
    }
    r->data[0] = 0x7Eu;
    r->data[1] = 0x00u;
    r->len = 2u;
    return (req[1] & SUPPRESS_POS_RSP) == 0u;
}

bool uds_handle_frame(uds_server_t *srv, const uint8_t *rx, uint8_t rx_dlc, uint8_t tx[8])
{
    if (rx_dlc < 2u) {
        return false;
    }
    uint8_t pci_type = rx[0] >> 4;
    uint8_t len = rx[0] & 0x0Fu;
    if ((pci_type != 0u) || (len == 0u) || (len > SF_MAX_LEN) || (len > (uint8_t)(rx_dlc - 1u))) {
        return false; /* not a valid single frame; multi-frame is on the roadmap */
    }

    const uint8_t *req = &rx[1];
    resp_t r = {{0}, 0u};
    bool send;

    switch (req[0]) {
    case UDS_SID_SESSION_CONTROL: send = svc_session(srv, req, len, &r); break;
    case UDS_SID_ECU_RESET:       send = svc_reset(srv, req, len, &r); break;
    case UDS_SID_CLEAR_DTC:       send = svc_clear_dtc(srv, req, len, &r); break;
    case UDS_SID_READ_DTC:        send = svc_read_dtc(srv, req, len, &r); break;
    case UDS_SID_READ_DID:        send = svc_read_did(srv, req, len, &r); break;
    case UDS_SID_TESTER_PRESENT:  send = svc_tester_present(req, len, &r); break;
    default:
        negative(&r, req[0], UDS_NRC_SERVICE_NOT_SUPPORTED);
        send = true;
        break;
    }

    if (!send) {
        return false;
    }
    memset(tx, UDS_PADDING, 8);
    tx[0] = r.len;
    memcpy(&tx[1], r.data, r.len);
    return true;
}
