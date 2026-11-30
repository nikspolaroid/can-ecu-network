#include "twai_port.h"

#include <Arduino.h>
#include <string.h>

#include "driver/twai.h"

bool can_begin(int tx_pin, int rx_pin)
{
    twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)tx_pin, (gpio_num_t)rx_pin, TWAI_MODE_NORMAL);
    g.rx_queue_len = 32;
    g.tx_queue_len = 16;
    twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    if (twai_driver_install(&g, &t, &f) != ESP_OK) {
        return false;
    }
    return twai_start() == ESP_OK;
}

bool can_send(const CanFrame &f)
{
    twai_message_t m = {};
    m.identifier = f.id;
    m.extd = f.extended ? 1 : 0;
    m.data_length_code = f.dlc > 8 ? 8 : f.dlc;
    memcpy(m.data, f.data, m.data_length_code);
    return twai_transmit(&m, 0) == ESP_OK;
}

bool can_receive(CanFrame &f)
{
    twai_message_t m;
    if (twai_receive(&m, 0) != ESP_OK || m.rtr) {
        return false;
    }
    f.id = m.identifier;
    f.extended = m.extd;
    f.dlc = m.data_length_code > 8 ? 8 : m.data_length_code;
    memcpy(f.data, m.data, f.dlc);
    return true;
}

void can_recover_if_bus_off()
{
    twai_status_info_t s;
    if (twai_get_status_info(&s) != ESP_OK) {
        return;
    }
    if (s.state == TWAI_STATE_BUS_OFF) {
        twai_initiate_recovery();
    } else if (s.state == TWAI_STATE_STOPPED) {
        twai_start();  // recovery finished
    }
}
