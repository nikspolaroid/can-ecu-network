/* Vehicle ECU on STM32 Nucleo-F446RE.
 * - receives SensorData 0x100 from the ESP32 (E2E + timeout monitoring)
 * - drives a servo from the throttle (Normal), half range (Limp, over-temperature) or 0 deg (Fault)
 * - LD2 shows the state: on = Normal, slow blink = Limp, fast blink = Fault
 * - sends EcuStatus 0x200 every 100 ms, stores DTCs, answers UDS on 0x7E0 -> 0x7E8
 *
 * Pins: CAN1 RX = PB8 (D15), CAN1 TX = PB9 (D14), servo = PA6 (D12, TIM3_CH1), LD2 = PA5.
 * Clock: default 16 MHz HSI (no PLL), so APB1 and TIM3 run at 16 MHz.
 * CAN bit timing: 16 MHz / 2 = 8 MHz -> 16 tq per bit (1 + 13 + 2) = 500 kbit/s, sample point 87.5 %.
 */
#include "stm32f4xx_hal.h"

#include "can_msgs.h"
#include "e2e.h"
#include "uds.h"

#define SW_VERSION_MAJOR 0u
#define SW_VERSION_MINOR 2u
#define SW_VERSION_PATCH 0u

#define DTC_SENSOR_LOST   0xC10000u
#define DTC_SENSOR_E2E    0xC10100u
#define DTC_OVER_TEMP     0x010100u
#define OVER_TEMP_LIMIT_C 80.0f
#define E2E_MAX_DELTA     2u
#define E2E_ERRORS_TO_DTC 3u

static CAN_HandleTypeDef hcan1;
static TIM_HandleTypeDef htim3;
static uds_server_t uds;
static e2e_rx_state_t sensor_e2e;

static sensor_data_t sensor;
static uint8_t sensor_raw[8];
static uint32_t sensor_last_rx_ms;
static uint8_t sensor_e2e_errors;
static ecu_status_t status;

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

static void gpio_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_5; /* LD2 */
    g.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(GPIOA, &g);

    g.Pin = GPIO_PIN_6; /* servo, TIM3_CH1 */
    g.Mode = GPIO_MODE_AF_PP;
    g.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOA, &g);

    g.Pin = GPIO_PIN_8 | GPIO_PIN_9; /* CAN1 */
    g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    g.Alternate = GPIO_AF9_CAN1;
    HAL_GPIO_Init(GPIOB, &g);
}

static void servo_init(void)
{
    __HAL_RCC_TIM3_CLK_ENABLE();
    htim3.Instance = TIM3;
    htim3.Init.Prescaler = 15;   /* 16 MHz / 16 = 1 MHz -> 1 us per tick */
    htim3.Init.Period = 19999;   /* 20 ms = 50 Hz */
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) {
        error_handler();
    }
    TIM_OC_InitTypeDef oc = {0};
    oc.OCMode = TIM_OCMODE_PWM1;
    oc.Pulse = 500;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_1) != HAL_OK ||
        HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK) {
        error_handler();
    }
}

static void servo_write(uint8_t angle)
{
    if (angle > 180u) {
        angle = 180u;
    }
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 500u + (uint32_t)angle * 2000u / 180u);
    status.servo_angle_deg = angle;
}

static void can_init(void)
{
    __HAL_RCC_CAN1_CLK_ENABLE();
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
    CAN_FilterTypeDef f = {0};
    f.FilterBank = 0;
    f.FilterMode = CAN_FILTERMODE_IDLIST;
    f.FilterScale = CAN_FILTERSCALE_16BIT;
    f.FilterIdHigh = CAN_ID_SENSOR_DATA << 5;
    f.FilterIdLow = CAN_ID_UDS_REQUEST << 5;
    f.FilterMaskIdHigh = CAN_ID_SENSOR_DATA << 5;
    f.FilterMaskIdLow = CAN_ID_UDS_REQUEST << 5;
    f.FilterFIFOAssignment = CAN_RX_FIFO0;
    f.FilterActivation = ENABLE;
    f.SlaveStartFilterBank = 14;
    if (HAL_CAN_ConfigFilter(&hcan1, &f) != HAL_OK || HAL_CAN_Start(&hcan1) != HAL_OK) {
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
    case 0x0200u: if (max_len < 1u) return -1; buf[0] = status.servo_angle_deg; return 1;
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
            if (e2e_is_valid(e2e_check(&sensor_e2e, data))) {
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

static void control_step(uint32_t now)
{
    status.sensor_timeout = (now - sensor_last_rx_ms) > RX_TIMEOUT_MS;
    status.e2e_fault = sensor_e2e_errors >= E2E_ERRORS_TO_DTC;
    status.over_temp = !status.sensor_timeout && (sensor.temperature_c > OVER_TEMP_LIMIT_C);

    uds_report_dtc(&uds, DTC_SENSOR_LOST, status.sensor_timeout);
    uds_report_dtc(&uds, DTC_SENSOR_E2E, status.e2e_fault);
    uds_report_dtc(&uds, DTC_OVER_TEMP, status.over_temp);

    GPIO_PinState led;
    if (status.sensor_timeout || status.e2e_fault) {
        status.mode = OP_MODE_FAULT; /* safe state */
        servo_write(0u);
        led = ((now / 100u) % 2u) ? GPIO_PIN_SET : GPIO_PIN_RESET;
    } else if (status.over_temp) {
        status.mode = OP_MODE_LIMP; /* derate to half range */
        servo_write((uint8_t)(sensor.throttle_pct * 9u / 10u));
        led = ((now / 500u) % 2u) ? GPIO_PIN_SET : GPIO_PIN_RESET;
    } else {
        status.mode = OP_MODE_NORMAL;
        servo_write((uint8_t)(sensor.throttle_pct * 18u / 10u));
        led = GPIO_PIN_SET;
    }
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, led);
}

static void send_status(uint32_t now)
{
    status.active_dtc_count = uds_count_dtc(&uds, UDS_DTC_TEST_FAILED);
    status.uptime_s = (uint16_t)(now / 1000u);
    uint8_t data[8];
    pack_ecu_status(&status, data);
    can_send(CAN_ID_ECU_STATUS, data);
}

int main(void)
{
    HAL_Init();
    gpio_init();
    servo_init();
    can_init();
    uds_init(&uds, read_did);
    e2e_rx_init(&sensor_e2e, E2E_DATA_ID_SENSOR_DATA, E2E_MAX_DELTA);

    uint32_t next_status = HAL_GetTick();

    /* Simple cooperative loop. Moving to FreeRTOS tasks is a roadmap item. */
    for (;;) {
        uint32_t now = HAL_GetTick();
        process_rx(now);
        control_step(now);

        if ((int32_t)(now - next_status) >= 0) {
            next_status += CYCLE_ECU_STATUS_MS;
            send_status(now);
        }
        if (uds.reset_requested) {
            HAL_Delay(5); /* let the positive response leave the mailbox */
            NVIC_SystemReset();
        }
    }
}
