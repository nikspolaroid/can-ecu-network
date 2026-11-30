// Actuator ECU (ESP32 #2): follows ActuatorCmd (0x200), goes to a safe state on timeout or E2E error,
// and reports ActuatorStatus (0x210) every 50 ms.
#include <Arduino.h>

#include "../common_esp32/twai_port.h"
#include "can_msgs.h"
#include "e2e.h"

static constexpr int PIN_SERVO = 18;
static constexpr int PIN_LED = 2;
static constexpr int CH_SERVO = 0;
static constexpr int CH_LED = 1;
static constexpr uint8_t SAFE_SERVO_ANGLE = 0;
static constexpr uint8_t E2E_MAX_DELTA = 2;
static constexpr uint8_t E2E_ERRORS_TO_FAULT = 3;

static e2e_rx_state_t e2e_rx;
static e2e_tx_state_t e2e_tx;
static uint32_t last_valid_cmd_ms = 0;
static uint32_t next_status_ms = 0;
static uint8_t e2e_error_count = 0;
static actuator_status_t status = {};

static void servo_write(uint8_t angle)
{
    // 50 Hz, 16-bit: 0.5 ms .. 2.5 ms pulse
    const uint32_t us = 500 + (uint32_t)angle * 2000 / 180;
    ledcWrite(CH_SERVO, us * 65535 / 20000);
    status.servo_angle_deg = angle;
}

static void led_write(uint8_t pct)
{
    ledcWrite(CH_LED, (uint32_t)pct * 255 / 100);
}

static void enter_safe_state()
{
    servo_write(SAFE_SERVO_ANGLE);
    // blink LED at 2 Hz to show the fault
    led_write(((millis() / 250) % 2) ? 100 : 0);
    status.safe_state = true;
}

void setup()
{
    Serial.begin(115200);
    ledcSetup(CH_SERVO, 50, 16);
    ledcAttachPin(PIN_SERVO, CH_SERVO);
    ledcSetup(CH_LED, 1000, 8);
    ledcAttachPin(PIN_LED, CH_LED);

    e2e_rx_init(&e2e_rx, E2E_DATA_ID_ACTUATOR_CMD, E2E_MAX_DELTA);
    e2e_tx_init(&e2e_tx, E2E_DATA_ID_ACTUATOR_STATUS);
    if (!can_begin(CAN_TX_PIN, CAN_RX_PIN)) {
        Serial.println("TWAI init failed");
    }
    status.safe_state = true;  // until the first valid command arrives
    Serial.println("actuator_ecu up");
}

void loop()
{
    const uint32_t now = millis();
    can_recover_if_bus_off();

    CanFrame f;
    while (can_receive(f)) {
        if (f.id != CAN_ID_ACTUATOR_CMD || f.dlc != 8) {
            continue;
        }
        const e2e_status_t e = e2e_check(&e2e_rx, f.data);
        if (!e2e_is_valid(e)) {
            if (e2e_error_count < 255) {
                e2e_error_count++;
            }
            continue;
        }
        e2e_error_count = 0;
        last_valid_cmd_ms = now;

        actuator_cmd_t cmd;
        unpack_actuator_cmd(f.data, &cmd);
        if (cmd.mode == OP_MODE_NORMAL || cmd.mode == OP_MODE_LIMP) {
            servo_write(cmd.servo_angle_deg);
            led_write(cmd.led_brightness_pct);
            status.safe_state = false;
        } else {
            status.safe_state = true;
        }
    }

    status.fault_timeout = (now - last_valid_cmd_ms) > RX_TIMEOUT_MS;
    status.fault_e2e = e2e_error_count >= E2E_ERRORS_TO_FAULT;
    if (status.fault_timeout || status.fault_e2e || status.safe_state) {
        enter_safe_state();
    }

    if ((int32_t)(now - next_status_ms) >= 0) {
        next_status_ms = now + CYCLE_ACTUATOR_STATUS_MS;
        CanFrame tx = {};
        tx.id = CAN_ID_ACTUATOR_STATUS;
        tx.dlc = 8;
        pack_actuator_status(&status, tx.data);
        e2e_protect(&e2e_tx, tx.data);
        can_send(tx);
    }
}
