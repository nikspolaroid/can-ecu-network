// Sensor ECU (ESP32 #1): reads two pots and sends E2E-protected SensorData (0x100) every 20 ms.
#include <Arduino.h>

#include "../common_esp32/twai_port.h"
#include "can_msgs.h"
#include "e2e.h"

static constexpr int PIN_THROTTLE = 34;  // ADC1
static constexpr int PIN_TEMP = 35;      // ADC1, pot simulates a temperature sensor

static e2e_tx_state_t e2e_tx;
static uint32_t next_tx_ms = 0;
static float speed_kmh = 0.0f;

void setup()
{
    Serial.begin(115200);
    analogReadResolution(12);
    e2e_tx_init(&e2e_tx, E2E_DATA_ID_SENSOR_DATA);
    if (!can_begin(CAN_TX_PIN, CAN_RX_PIN)) {
        Serial.println("TWAI init failed");
    }
    Serial.println("sensor_ecu up");
}

void loop()
{
    const uint32_t now = millis();
    can_recover_if_bus_off();

    if ((int32_t)(now - next_tx_ms) < 0) {
        return;
    }
    next_tx_ms += CYCLE_SENSOR_DATA_MS;  // fixed rate, no drift

    sensor_data_t s;
    s.throttle_pct = (uint8_t)(analogRead(PIN_THROTTLE) * 100 / 4095);
    s.temperature_c = -40.0f + analogRead(PIN_TEMP) * 127.5f / 4095.0f;

    // Very simple vehicle model: speed follows throttle with a first-order lag.
    const float target = s.throttle_pct * 1.6f;
    speed_kmh += (target - speed_kmh) * 0.02f;
    s.speed_kmh = speed_kmh;

    CanFrame f = {};
    f.id = CAN_ID_SENSOR_DATA;
    f.dlc = 8;
    pack_sensor_data(&s, f.data);
    e2e_protect(&e2e_tx, f.data);

    if (!can_send(f)) {
        Serial.println("tx queue full");
    }
}
