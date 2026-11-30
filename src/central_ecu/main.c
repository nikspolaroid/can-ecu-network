/* Central ECU (STM32 Nucleo-F446RE, bxCAN1 on PB8/PB9 = Arduino D15/D14).
 * - receives SensorData 0x100 (E2E + timeout monitoring)
 * - computes ActuatorCmd 0x200 every 20 ms and CentralStatus 0x300 every 100 ms
 * - stores DTCs and answers UDS requests on 0x7E0 -> 0x7E8
 *
 * Clock: default 16 MHz HSI (no PLL), so APB1 = 16 MHz.
 * CAN bit timing: 16 MHz / prescaler 2 = 8 MHz = 16 tq per bit (1 + 13 + 2) = 500 kbit/s, sample point 87.5 %.
 */
#include "stm32f4xx_hal.h"

#include "can_msgs.h"
#include "e2e.h"
#include "uds.h"

#define SW_VERSION_MAJOR 0u
#define SW_VERSION_MINOR 1u
#define SW_VERSION_PATCH 0u

#define DTC_SENSOR_LOST     0xC10000u
#define DTC_SENSOR_E2E      0xC10100u
#define DTC_OVER_TEMP       0x010100u
#define OVER_TEMP_LIMIT_C   80.0f
#define E2E_MAX_DELTA       2u
#define E2E_ERRORS_TO_DTC   3u

static CAN_HandleTypeDef hcan1;
static uds_server_t uds;
static e2e_rx_state_t sensor_e2e;
static e2e_tx_state_t cmd_e2e;

static sensor_data_t sensor;
static uint8_t sensor_raw[8];
static uint32_t sensor_last_rx_ms;
static uint8_t sensor_e2e_errors;
static bool sensor_timeout = true;
static bool over_temp;

void SysTick_Handler(void)
{
    HAL_IncTick();
}

static void error_handler(void)
{
    __disable_irq();
    for (;;) {
    }
}

static void can_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_CAN1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF9_CAN1;
    HAL_GPIO_Init(GPIOB, &gpio);

    hcan1.Instance = CAN1;
    hcan1.Init.Prescaler = 2;
    hcan1.Init.Mode = CAN_MODE_NORMAL;
    hcan1.Init.SyncJumpWidth = CAN_SJW_1TQ;
    hcan1.Init.TimeSeg1 = CAN_BS1_13TQ;
    hcan1.Init.TimeSeg2 = CAN_BS2_2TQ;
    hcan1.Init.TimeTriggeredMode = DISABLE;
    hcan1.Init.AutoBusOff = ENABLE;   /* automatic bus-off recovery */
    hcan1.Init.AutoWakeUp = DISABLE;
    hcan1.Init.AutoRetransmission = ENABLE;
    hcan1.Init.ReceiveFifoLocked = DISABLE;
    hcan1.Init.TransmitFifoPriority = ENABLE;
    if (HAL_CAN_Init(&hcan1) != HAL_OK) {
        error_handler();
    }

    /* Hardware filter: accept only 0x100 and 0x7E0 (16-bit ID list mode). */
    CAN_FilterTypeDef filt = {0};
    filt.FilterBank = 0;
    filt.FilterMode = CAN_FILTERMODE_IDLIST;
    filt.FilterScale = CAN_FILTERSCALE_16BIT;
    filt.FilterIdHigh = CAN_ID_SENSOR_DATA << 5;
    filt.FilterIdLow = CAN_ID_UDS_REQUEST << 5;
    filt.FilterMaskIdHigh = CAN_ID_SENSOR_DATA << 5;
    filt.FilterMaskIdLow = CAN_ID_UDS_REQUEST << 5;
    filt.FilterFIFOAssignment = CAN_RX_FIFO0;
    filt.FilterActivation = ENABLE;
    filt.SlaveStartFilterBank = 14;
    if (HAL_CAN_ConfigFilter(&hcan1, &filt) != HAL_OK) {
        error_handler();
    }
    if (HAL_CAN_Start(&hcan1) != HAL_OK) {
        error_handler();
    }
}

static void can_send(uint32_t id, const uint8_t data[8])
{
    CAN_TxHeaderTypeDef hdr = {0};
    uint32_t mailbox;
    hdr.StdId = id;
    hdr.IDE = CAN_ID_STD;
    hdr.RTR = CAN_RTR_DATA;
    hdr.DLC = 8;
    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan1) > 0u) {
        (void)HAL_CAN_AddTxMessage(&hcan1, &hdr, (uint8_t *)data, &mailbox);
    }
}

static int read_did(uint16_t did, uint8_t *buf, uint8_t max_len)
{
    switch (did) {
    case 0x0100u: if (max_len < 1u) return -1; buf[0] = sensor_raw[2]; return 1;
    case 0x0101u: if (max_len < 1u) return -1; buf[0] = sensor_raw[3]; return 1;
    case 0x0102u: if (max_len < 2u) return -1; buf[0] = sensor_raw[5]; buf[1] = sensor_raw[4]; return 2; /* big endian on UDS */
    case 0xF195u:
        if (max_len < 3u) return -1;
        buf[0] = SW_VERSION_MAJOR; buf[1] = SW_VERSION_MINOR; buf[2] = SW_VERSION_PATCH;
        return 3;
    default: return -1;
    }
}

static void process_rx(uint32_t now)
{
    CAN_RxHeaderTypeDef hdr;
    uint8_t data[8];

    while (HAL_CAN_GetRxFifoFillLevel(&hcan1, CAN_RX_FIFO0) > 0u) {
        if (HAL_CAN_GetRxMessage(&hcan1, CAN_RX_FIFO0, &hdr, data) != HAL_OK || hdr.IDE != CAN_ID_STD) {
            continue;
        }
        if (hdr.StdId == CAN_ID_SENSOR_DATA && hdr.DLC == 8u) {
            e2e_status_t st = e2e_check(&sensor_e2e, data);
            if (e2e_is_valid(st)) {
                sensor_e2e_errors = 0u;
                sensor_last_rx_ms = now;
                for (int i = 0; i < 8; i++) {
                    sensor_raw[i] = data[i];
                }
                unpack_sensor_data(data, &sensor);
            } else if (sensor_e2e_errors < 255u) {
                sensor_e2e_errors++;
            }
        } else if (hdr.StdId == CAN_ID_UDS_REQUEST) {
            uint8_t resp[8];
            if (uds_handle_frame(&uds, data, (uint8_t)hdr.DLC, resp)) {
                can_send(CAN_ID_UDS_RESPONSE, resp);
            }
        }
    }
}

static void monitor_faults(uint32_t now)
{
    sensor_timeout = (now - sensor_last_rx_ms) > RX_TIMEOUT_MS;
    over_temp = !sensor_timeout && (sensor.temperature_c > OVER_TEMP_LIMIT_C);

    uds_report_dtc(&uds, DTC_SENSOR_LOST, sensor_timeout);
    uds_report_dtc(&uds, DTC_SENSOR_E2E, sensor_e2e_errors >= E2E_ERRORS_TO_DTC);
    uds_report_dtc(&uds, DTC_OVER_TEMP, over_temp);
}

static void send_actuator_cmd(void)
{
    actuator_cmd_t cmd;
    if (sensor_timeout || sensor_e2e_errors >= E2E_ERRORS_TO_DTC) {
        cmd.mode = OP_MODE_FAULT;
        cmd.servo_angle_deg = 0u;
        cmd.led_brightness_pct = 0u;
    } else if (over_temp) {
        cmd.mode = OP_MODE_LIMP; /* derate: half the requested deflection */
        cmd.servo_angle_deg = (uint8_t)(sensor.throttle_pct * 9u / 10u);
        cmd.led_brightness_pct = 100u;
    } else {
        cmd.mode = OP_MODE_NORMAL;
        cmd.servo_angle_deg = (uint8_t)(sensor.throttle_pct * 18u / 10u);
        cmd.led_brightness_pct = sensor.throttle_pct;
    }

    uint8_t data[8] = {0};
    pack_actuator_cmd(&cmd, data);
    e2e_protect(&cmd_e2e, data);
    can_send(CAN_ID_ACTUATOR_CMD, data);
}

static void send_central_status(uint32_t now)
{
    central_status_t st;
    st.active_dtc_count = uds_count_dtc(&uds, UDS_DTC_TEST_FAILED);
    st.sensor_timeout = sensor_timeout;
    st.over_temp = over_temp;
    st.uptime_s = (uint16_t)(now / 1000u);

    uint8_t data[8];
    pack_central_status(&st, data);
    can_send(CAN_ID_CENTRAL_STATUS, data);
}

int main(void)
{
    HAL_Init();
    can_init();
    uds_init(&uds, read_did);
    e2e_rx_init(&sensor_e2e, E2E_DATA_ID_SENSOR_DATA, E2E_MAX_DELTA);
    e2e_tx_init(&cmd_e2e, E2E_DATA_ID_ACTUATOR_CMD);

    uint32_t next_cmd = HAL_GetTick();
    uint32_t next_status = next_cmd;

    /* Simple cooperative scheduler. Moving to FreeRTOS tasks is a roadmap item. */
    for (;;) {
        uint32_t now = HAL_GetTick();
        process_rx(now);
        monitor_faults(now);

        if ((int32_t)(now - next_cmd) >= 0) {
            next_cmd += CYCLE_ACTUATOR_CMD_MS;
            send_actuator_cmd();
        }
        if ((int32_t)(now - next_status) >= 0) {
            next_status += CYCLE_CENTRAL_STATUS_MS;
            send_central_status(now);
        }
        if (uds.reset_requested) {
            HAL_Delay(5); /* let the positive response leave the mailbox */
            NVIC_SystemReset();
        }
    }
}
