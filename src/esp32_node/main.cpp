// ESP32 node: has two jobs.
//  1. Sensor: reads two pots and sends E2E-protected SensorData (0x100) every 20 ms.
//  2. Gateway: a USB-CAN adapter using the Lawicel/SLCAN ASCII protocol, so the laptop
//     (python-can, SavvyCAN, tools/uds_tester.py) can see and send frames on the bus.
//
// The TWAI controller does not receive its own frames, so every frame this node transmits
// is also echoed to the host. That way the laptop sees all bus traffic.
//
// SLCAN commands (each ends with '\r'):
//   O open   C close   S6 500 kbit/s (other rates rejected)   V version   N serial   F status
//   tIIILDD..  send standard frame        TIIIIIIIILDD..  send extended frame
#include <Arduino.h>

#include "can_msgs.h"
#include "e2e.h"
#include "twai_port.h"

static constexpr int PIN_THROTTLE = 34;  // ADC1
static constexpr int PIN_TEMP = 35;      // ADC1, pot simulates a temperature sensor
static constexpr uint32_t SERIAL_BAUD = 115200;
static constexpr char CR = '\r';
static constexpr char BEL = 7;

static e2e_tx_state_t e2e_tx;
static uint32_t next_sensor_ms = 0;
static float speed_kmh = 0.0f;

static bool slcan_open = false;
static char line[32];
static size_t line_len = 0;

// ---------------------------------------------------------------- SLCAN host side

static void host_write_frame(const CanFrame &f)
{
    if (!slcan_open) return;
    char buf[32];
    int n = f.extended ? snprintf(buf, sizeof(buf), "T%08lX%u", (unsigned long)f.id, f.dlc)
                       : snprintf(buf, sizeof(buf), "t%03lX%u", (unsigned long)f.id, f.dlc);
    for (uint8_t i = 0; i < f.dlc; i++) {
        n += snprintf(buf + n, sizeof(buf) - n, "%02X", f.data[i]);
    }
    buf[n++] = CR;
    Serial.write((const uint8_t *)buf, n);
}

static bool send_and_echo(const CanFrame &f)
{
    if (!can_send(f)) return false;
    host_write_frame(f);
    return true;
}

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

static bool slcan_transmit(const char *cmd, size_t len, bool extended)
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
    return can_send(f);  // python-can does not expect its own frames back
}

static void slcan_command(const char *cmd, size_t len)
{
    bool ok = false;
    switch (cmd[0]) {
    case 'O': slcan_open = true; ok = true; break;
    case 'C': slcan_open = false; ok = true; break;
    case 'S': ok = (len == 2 && cmd[1] == '6'); break;
    case 'V': Serial.print("V0101"); ok = true; break;
    case 'N': Serial.print("NA001"); ok = true; break;
    case 'F': Serial.print("F00"); ok = true; break;
    case 't':
    case 'T':
        if (slcan_open && slcan_transmit(cmd, len, cmd[0] == 'T')) {
            Serial.print(cmd[0] == 'T' ? 'Z' : 'z');
            ok = true;
        }
        break;
    default: break;
    }
    Serial.print(ok ? CR : BEL);
}

static void slcan_poll()
{
    while (Serial.available()) {
        const char c = (char)Serial.read();
        if (c == CR) {
            if (line_len > 0) {
                line[line_len] = '\0';
                slcan_command(line, line_len);
            }
            line_len = 0;
        } else if (c != '\n' && line_len < sizeof(line) - 1) {
            line[line_len++] = c;
        }
    }

    CanFrame f;
    while (can_receive(f)) {
        host_write_frame(f);
    }
}

// ---------------------------------------------------------------- sensor side

static void sensor_task(uint32_t now)
{
    if ((int32_t)(now - next_sensor_ms) < 0) return;
    next_sensor_ms += CYCLE_SENSOR_DATA_MS;  // fixed rate, no drift

    sensor_data_t s;
    s.throttle_pct = (uint8_t)(analogRead(PIN_THROTTLE) * 100 / 4095);
    s.temperature_c = -40.0f + analogRead(PIN_TEMP) * 127.5f / 4095.0f;

    // Very simple vehicle model: speed follows throttle with a first-order lag.
    speed_kmh += (s.throttle_pct * 1.6f - speed_kmh) * 0.02f;
    s.speed_kmh = speed_kmh;

    CanFrame f = {};
    f.id = CAN_ID_SENSOR_DATA;
    f.dlc = 8;
    pack_sensor_data(&s, f.data);
    e2e_protect(&e2e_tx, f.data);
    send_and_echo(f);
}

void setup()
{
    Serial.begin(SERIAL_BAUD);
    analogReadResolution(12);
    e2e_tx_init(&e2e_tx, E2E_DATA_ID_SENSOR_DATA);
    can_begin(CAN_TX_PIN, CAN_RX_PIN);
    next_sensor_ms = millis();
}

void loop()
{
    can_recover_if_bus_off();
    slcan_poll();
    sensor_task(millis());
}
