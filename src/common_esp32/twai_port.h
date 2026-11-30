// Thin wrapper around the ESP32 TWAI (CAN) driver, shared by the three ESP32 nodes.
#pragma once

#include <stdint.h>

struct CanFrame {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[8];
    bool extended;
};

bool can_begin(int tx_pin, int rx_pin);  // 500 kbit/s, accept all
bool can_send(const CanFrame &f);        // non-blocking
bool can_receive(CanFrame &f);           // non-blocking, false if the RX queue is empty
void can_recover_if_bus_off();           // call periodically
