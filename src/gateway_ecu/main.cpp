// Gateway ECU (ESP32 #3): USB-CAN adapter using the Lawicel/SLCAN ASCII protocol.
// Works with python-can (interface="slcan") and SavvyCAN. The bus runs at a fixed 500 kbit/s.
//
// Supported commands (each ends with '\r'):
//   O  open        C  close        S6  set 500 kbit/s (other rates are rejected)
//   V  version     N  serial no.   F   status flags
//   tIIILDD..      send standard frame     TIIIIIIIILDD..  send extended frame
// Received frames go to the host as tIIILDD..\r (or TIIIIIIIILDD..\r).
#include <Arduino.h>

#include "../common_esp32/twai_port.h"

static constexpr uint32_t SERIAL_BAUD = 115200;
static constexpr char CR = '\r';
static constexpr char BEL = 7;

static bool channel_open = false;
static char line[32];
static size_t line_len = 0;

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool parse_hex(const char *s, size_t n, uint32_t &out)
{
    out = 0;
    for (size_t i = 0; i < n; i++) {
        const int v = hex_nibble(s[i]);
        if (v < 0) return false;
        out = (out << 4) | (uint32_t)v;
    }
    return true;
}

static bool handle_transmit(const char *cmd, size_t len, bool extended)
{
    const size_t id_len = extended ? 8 : 3;
    if (len < 1 + id_len + 1) return false;

    uint32_t id, dlc;
    if (!parse_hex(cmd + 1, id_len, id) || !parse_hex(cmd + 1 + id_len, 1, dlc) || dlc > 8) return false;
    if (len != 1 + id_len + 1 + dlc * 2) return false;

    CanFrame f = {};
    f.id = id;
    f.extended = extended;
    f.dlc = (uint8_t)dlc;
    for (uint32_t i = 0; i < dlc; i++) {
        uint32_t b;
        if (!parse_hex(cmd + 2 + id_len + i * 2, 2, b)) return false;
        f.data[i] = (uint8_t)b;
    }
    return can_send(f);
}

static void handle_command(const char *cmd, size_t len)
{
    bool ok = false;
    switch (cmd[0]) {
    case 'O': channel_open = true; ok = true; break;
    case 'C': channel_open = false; ok = true; break;
    case 'S': ok = (len == 2 && cmd[1] == '6'); break;  // 500 kbit/s only
    case 'V': Serial.print("V0101"); ok = true; break;
    case 'N': Serial.print("NA001"); ok = true; break;
    case 'F': Serial.print("F00"); ok = true; break;
    case 't':
    case 'T':
        if (channel_open && handle_transmit(cmd, len, cmd[0] == 'T')) {
            Serial.print(cmd[0] == 'T' ? 'Z' : 'z');
            ok = true;
        }
        break;
    default: break;
    }
    Serial.print(ok ? CR : BEL);
}

static void forward_rx_to_host()
{
    CanFrame f;
    while (can_receive(f)) {
        if (!channel_open) continue;
        char buf[32];
        int n = f.extended ? snprintf(buf, sizeof(buf), "T%08lX%u", (unsigned long)f.id, f.dlc)
                           : snprintf(buf, sizeof(buf), "t%03lX%u", (unsigned long)f.id, f.dlc);
        for (uint8_t i = 0; i < f.dlc; i++) {
            n += snprintf(buf + n, sizeof(buf) - n, "%02X", f.data[i]);
        }
        buf[n++] = CR;
        Serial.write((const uint8_t *)buf, n);
    }
}

void setup()
{
    Serial.begin(SERIAL_BAUD);
    can_begin(CAN_TX_PIN, CAN_RX_PIN);
}

void loop()
{
    can_recover_if_bus_off();

    while (Serial.available()) {
        const char c = (char)Serial.read();
        if (c == CR) {
            if (line_len > 0) {
                line[line_len] = '\0';
                handle_command(line, line_len);
            }
            line_len = 0;
        } else if (c != '\n' && line_len < sizeof(line) - 1) {
            line[line_len++] = c;
        }
    }

    forward_rx_to_host();
}
