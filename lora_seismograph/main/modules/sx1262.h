#include "anymodule.h"
#include "sx1262_config.h"
#include "sx1262_regs.h"
#include <string.h>
#include <stdlib.h>

static const char* TAG = "sx1262";

#define MAX_PAYLOAD 253
#define SPI SPI2_HOST

static spi_device_handle_t spi_handle;

static volatile bool recived = false;
static uint32_t timeout_ms = 5000;

static void IRAM_ATTR dio1_isr_handler(void *arg) {
    recived = true;
}

// ============================================================
// Низкоуровневый SPI
// ============================================================

static void init_module_spi() {
    spi_bus_config_t buscfg = {
        .miso_io_num = GPIO_MODULE_MISO,
        .mosi_io_num = GPIO_MODULE_MOSI,
        .sclk_io_num = GPIO_MODULE_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 300
    };

    ESP_ERROR_CHECK(spi_bus_initialize(SPI, &buscfg, SPI_DMA_CH_AUTO));

    gpio_pullup_en(GPIO_MODULE_MISO);
    gpio_pullup_en(GPIO_MODULE_MOSI);
    gpio_pullup_en(GPIO_MODULE_SCK);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = MODULE_FREQ,
        .mode = 0,
        .spics_io_num = GPIO_MODULE_CSN,
        .queue_size = 1,
    };

    ESP_ERROR_CHECK(spi_bus_add_device(SPI, &devcfg, &spi_handle));

    gpio_pullup_en(GPIO_MODULE_CSN);
}

static void init_module_pins() {
    // BUSY — вход, без прерывания
    gpio_config_t busy_conf = {
        .pin_bit_mask = (1ULL << GPIO_MODULE_BUSY),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&busy_conf);

    // DIO1 — вход с прерыванием по фронту
    gpio_config_t dio1_conf = {
        .pin_bit_mask = (1ULL << GPIO_MODULE_DIO1),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_POSEDGE
    };
    gpio_config(&dio1_conf);
}

static void sx1262_wait_busy() {
    TickType_t start = xTaskGetTickCount();
    while (gpio_get_level(GPIO_MODULE_BUSY) == 1) {
        if ((xTaskGetTickCount() - start) > pdMS_TO_TICKS(200)) {
            ESP_LOGW(TAG, "BUSY timeout");
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void sx1262_cmd(uint8_t opcode, const uint8_t *params, size_t len) {
    sx1262_wait_busy();

    uint8_t tx_buf[16];
    if (len + 1 > sizeof(tx_buf)) {
        ESP_LOGE(TAG, "cmd 0x%02X: params too long (%zu)", opcode, len);
        return;
    }
    tx_buf[0] = opcode;
    if (params && len > 0) memcpy(tx_buf + 1, params, len);

    spi_transaction_t trans = {
        .length = (len + 1) * 8,
        .tx_buffer = tx_buf,
    };
    ESP_ERROR_CHECK(spi_device_polling_transmit(spi_handle, &trans));
}

static uint8_t sx1262_get_status() {
    sx1262_wait_busy();
    uint8_t tx[2] = { SX_CMD_GET_STATUS, 0x00 };
    uint8_t rx[2] = { 0 };
    spi_transaction_t trans = { .length = 16, .tx_buffer = tx, .rx_buffer = rx };
    spi_device_polling_transmit(spi_handle, &trans);
    return rx[1];
}

static uint16_t sx1262_get_irq() {
    sx1262_wait_busy();
    uint8_t tx[3] = { SX_CMD_GET_IRQ_STATUS, 0x00, 0x00 };
    uint8_t rx[3] = { 0 };
    spi_transaction_t trans = { .length = 24, .tx_buffer = tx, .rx_buffer = rx };
    spi_device_polling_transmit(spi_handle, &trans);
    return ((uint16_t)rx[1] << 8) | rx[2];
}

static void sx1262_clear_irq(uint16_t mask) {
    uint8_t p[2] = { (uint8_t)(mask >> 8), (uint8_t)(mask & 0xFF) };
    sx1262_cmd(SX_CMD_CLEAR_IRQ_STATUS, p, 2);
}

static void sx1262_write_buffer(uint8_t offset, const uint8_t *data, size_t len) {
    sx1262_wait_busy();
    size_t total = 2 + len;
    uint8_t *buf = malloc(total);
    if (!buf) return;
    buf[0] = SX_CMD_WRITE_BUFFER;
    buf[1] = offset;
    memcpy(buf + 2, data, len);

    spi_transaction_t trans = { .length = total * 8, .tx_buffer = buf };
    spi_device_polling_transmit(spi_handle, &trans);
    free(buf);
}

static void sx1262_read_buffer(uint8_t offset, uint8_t *data, size_t len) {
    sx1262_wait_busy();
    size_t total = 3 + len;
    uint8_t *tx = calloc(total, 1);
    uint8_t *rx = malloc(total);
    if (!tx || !rx) { free(tx); free(rx); return; }
    tx[0] = SX_CMD_READ_BUFFER;
    tx[1] = offset;

    spi_transaction_t trans = { .length = total * 8, .tx_buffer = tx, .rx_buffer = rx };
    spi_device_polling_transmit(spi_handle, &trans);
    memcpy(data, rx + 3, len);
    free(tx);
    free(rx);
}

static void sx1262_set_dio_irq(uint16_t irq_mask, uint16_t dio1_mask,
                                uint16_t dio2_mask, uint16_t dio3_mask) {
    uint8_t p[8] = {
        (uint8_t)(irq_mask  >> 8), (uint8_t)(irq_mask  & 0xFF),
        (uint8_t)(dio1_mask >> 8), (uint8_t)(dio1_mask & 0xFF),
        (uint8_t)(dio2_mask >> 8), (uint8_t)(dio2_mask & 0xFF),
        (uint8_t)(dio3_mask >> 8), (uint8_t)(dio3_mask & 0xFF),
    };
    sx1262_cmd(SX_CMD_SET_DIO_IRQ_PARAMS, p, 8);
}

static void sx1262_set_standby(uint8_t mode) {
    sx1262_cmd(SX_CMD_SET_STANDBY, &mode, 1);
}

static void sx1262_get_rx_buffer_status(uint8_t *payload_len, uint8_t *rx_start) {
    sx1262_wait_busy();
    uint8_t tx[3] = { SX_CMD_GET_RX_BUFFER_STATUS, 0x00, 0x00 };
    uint8_t rx[3] = { 0 };
    spi_transaction_t trans = { .length = 24, .tx_buffer = tx, .rx_buffer = rx };
    spi_device_polling_transmit(spi_handle, &trans);
    *payload_len = rx[1];
    *rx_start = rx[2];
}

static void sx1262_get_packet_status(int8_t *rssi_pkt, int8_t *snr_pkt) {
    sx1262_wait_busy();
    uint8_t tx[4] = { SX_CMD_GET_PACKET_STATUS, 0x00, 0x00, 0x00 };
    uint8_t rx[4] = { 0 };
    spi_transaction_t trans = { .length = 32, .tx_buffer = tx, .rx_buffer = rx };
    spi_device_polling_transmit(spi_handle, &trans);
    *rssi_pkt = (int8_t)rx[1];
    *snr_pkt = (int8_t)rx[2];
}

static void sx1262_set_frequency(uint32_t freq_hz) {
    // FRF = freq * 2^25 / 32e6
    uint32_t frf = (uint32_t)((uint64_t)freq_hz * 33554432ULL / 32000000ULL);
    uint8_t p[4] = {
        (uint8_t)(frf >> 24),
        (uint8_t)(frf >> 16),
        (uint8_t)(frf >> 8),
        (uint8_t)(frf & 0xFF),
    };
    sx1262_cmd(SX_CMD_SET_RF_FREQUENCY, p, 4);
}

// ============================================================
// Публичные функции (те же имена!)
// ============================================================

esp_err_t module_send(const uint8_t *data, size_t len) {
    if (DISABLE_SEND) {
        ESP_LOGE(TAG, "sending disabled in driver config");
        return ESP_OK;
    }

    if (!data || len == 0 || len > MAX_PAYLOAD) {
        ESP_LOGE(TAG, "module_send: invalid len=%zu", len);
        return ESP_ERR_INVALID_ARG;
    }

    recived = false;

    sx1262_set_standby(SX_STDBY_RC);
    sx1262_clear_irq(SX_IRQ_ALL);

    sx1262_write_buffer(0, data, len);

    // Параметры пакета — длина payload для TX должна быть установлена
    uint8_t pkt_params[6] = {
        0x00, 0x08,           // preamble 8
        0x00,                 // explicit header
        (uint8_t)len,         // payload length
        0x01,                 // CRC on
        0x00,                 // standard IQ
    };
    sx1262_cmd(SX_CMD_SET_PACKET_PARAMS, pkt_params, 6);

    // SetTx с timeout=0 (без таймаута, ждём TX_DONE)
    uint8_t tx_params[3] = { 0x00, 0x00, 0x00 };
    sx1262_cmd(SX_CMD_SET_TX, tx_params, 3);

    TickType_t start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(timeout_ms)) {
        if (recived) {
            recived = false;
            uint16_t irq = sx1262_get_irq();
            sx1262_clear_irq(SX_IRQ_ALL);
            if (irq & SX_IRQ_TX_DONE) {
                ESP_LOGI(TAG, "TX done: %zu bytes", len);
                return ESP_OK;
            }
            if (irq & SX_IRQ_TIMEOUT) {
                ESP_LOGE(TAG, "TX timeout");
                return ESP_ERR_TIMEOUT;
            }
            ESP_LOGW(TAG, "TX unexpected irq=0x%04X", irq);
            return ESP_FAIL;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }

    ESP_LOGE(TAG, "module_send: timeout");
    return ESP_ERR_TIMEOUT;
}

void module_waitRecive() {
    recived = false;

    sx1262_set_standby(SX_STDBY_RC);
    sx1262_clear_irq(SX_IRQ_ALL);

    // Параметры пакета для RX (длина payload = 0, чип заполнит сам)
    uint8_t pkt_params[6] = {
        0x00, 0x08,
        0x00,
        0x00,
        0x01,
        0x00,
    };
    sx1262_cmd(SX_CMD_SET_PACKET_PARAMS, pkt_params, 6);

    // Single RX mode: принять один пакет и вернуться в standby
    uint8_t rx_params[3] = { 0x00, 0x00, 0x00 };
    sx1262_cmd(SX_CMD_SET_RX, rx_params, 3);
}

bool module_isRecived() {
    return recived;
}

esp_err_t module_receive(uint8_t *buffer, size_t max_len, size_t *out_len) {
    recived = false;

    uint16_t irq = sx1262_get_irq();
    sx1262_clear_irq(SX_IRQ_ALL);

    if (irq & SX_IRQ_CRC_ERR) {
        ESP_LOGW(TAG, "RX CRC error");
        return ESP_FAIL;
    }
    if (!(irq & SX_IRQ_RX_DONE)) {
        ESP_LOGW(TAG, "RX_DONE not set, irq=0x%04X", irq);
        return ESP_FAIL;
    }

    uint8_t pkt_len = 0;
    uint8_t rx_start = 0;
    sx1262_get_rx_buffer_status(&pkt_len, &rx_start);

    if (pkt_len == 0 || pkt_len > max_len) {
        ESP_LOGW(TAG, "module_receive: bad len=%u (max=%zu)", pkt_len, max_len);
        return ESP_FAIL;
    }

    sx1262_read_buffer(rx_start, buffer, pkt_len);

    int8_t rssi_pkt = 0, snr_pkt = 0;
    sx1262_get_packet_status(&rssi_pkt, &snr_pkt);
    float rssi = -(float)rssi_pkt / 2.0f;
    float snr  =  (float)snr_pkt  / 4.0f;

    *out_len = pkt_len;

    ESP_LOGI(TAG, "RX %u bytes RSSI=%.1f SNR=%.1f", pkt_len, rssi, snr);
    return ESP_OK;
}

esp_err_t module_idle() {
    sx1262_set_standby(SX_STDBY_RC);
    return ESP_OK;
}

static void module_test(int num) {
    ESP_LOGI(TAG, "TEST MODULE %i", num);
    uint8_t status = sx1262_get_status();
    uint8_t chip_mode = (status >> 4) & 0x07;
    ESP_LOGI(TAG, "STATUS   : 0x%02X", status);
    ESP_LOGI(TAG, "CHIP_MODE: %u", chip_mode);
}

void module_debug() {
    uint8_t status = sx1262_get_status();
    uint8_t chip_mode = (status >> 4) & 0x07;

    switch (chip_mode) {
        case 0x2: ESP_LOGI(TAG, "Current state: STBY_RC (%u)", chip_mode); break;
        case 0x3: ESP_LOGI(TAG, "Current state: STBY_XOSC (%u)", chip_mode); break;
        case 0x4: ESP_LOGI(TAG, "Current state: FS (%u)", chip_mode); break;
        case 0x5: ESP_LOGI(TAG, "Current state: RX (%u)", chip_mode); break;
        case 0x6: ESP_LOGI(TAG, "Current state: TX (%u)", chip_mode); break;
        default:  ESP_LOGW(TAG, "Current state: mode=%u, status=0x%02X",
                           chip_mode, status); break;
    }
}

esp_err_t module_init() {
    init_module_spi();
    init_module_pins();

    // Без NRESET пина полагаемся на power-on reset модуля.
    // Если модуль «завис» — нужно кратковременно снять питание.
    vTaskDelay(pdMS_TO_TICKS(50));

    sx1262_set_standby(SX_STDBY_RC);
    vTaskDelay(pdMS_TO_TICKS(10));

    module_test(1);

    // Регулятор: 0x01 = DC-DC, 0x00 = LDO.
    // У большинства DX-LR30 установлен DC-DC. Если модуль не стартует — поменяйте на 0x00.
    uint8_t reg_mode = 0x01;
    sx1262_cmd(SX_CMD_SET_REGULATOR_MODE, &reg_mode, 1);

    // DIO2 управляет антенным переключателем (TXEN/RXEN на плате модуля)
    uint8_t dio2_rf = 0x01;
    sx1262_cmd(SX_CMD_SET_DIO2_AS_RF_SWITCH, &dio2_rf, 1);

    // PA config для SX1262 (до +22 dBm)
    uint8_t pa_config[4] = {
        0x04,  // paDutyCycle
        0x07,  // hpMax
        0x00,  // deviceSel = SX1262
        0x01,  // paLut
    };
    sx1262_cmd(SX_CMD_SET_PA_CONFIG, pa_config, 4);

    // Буферы TX/RX начинаются с 0
    uint8_t buf_base[2] = { 0x00, 0x00 };
    sx1262_cmd(SX_CMD_SET_BUFFER_BASE_ADDRESS, buf_base, 2);

    // Тип модуляции: LoRa
    uint8_t pkt_type = SX_PKT_TYPE_LORA;
    sx1262_cmd(SX_CMD_SET_PACKET_TYPE, &pkt_type, 1);

    // Частота: 868.3 МГц (SX1262 стандарт)
    sx1262_set_frequency(868300000);
    // Для 433.92 МГц: sx1262_set_frequency(433920000);
    // Для 915 МГц:    sx1262_set_frequency(915000000);

    // Калибровка image для 868/915 МГц
    uint8_t cal_img[2] = { 0x6B, 0x6F };
    sx1262_cmd(SX_CMD_CALIBRATE_IMAGE, cal_img, 2);

    // Параметры модуляции LoRa: SF10, BW125, CR4/5, LDRO off
    uint8_t mod_params[4] = {
        SX_LORA_SF10,
        SX_LORA_BW_125,
        SX_LORA_CR_4_5,
        0x00,
    };
    sx1262_cmd(SX_CMD_SET_MODULATION_PARAMS, mod_params, 4);

    // Параметры пакета по умолчанию
    uint8_t pkt_params[6] = {
        0x00, 0x08,
        0x00,
        0x00,
        0x01,
        0x00,
    };
    sx1262_cmd(SX_CMD_SET_PACKET_PARAMS, pkt_params, 6);

    // Мощность TX: +14 dBm, ramp 200 us
    uint8_t tx_params[2] = { 0x0E, 0x04 };
    sx1262_cmd(SX_CMD_SET_TX_PARAMS, tx_params, 2);

    // IRQ: TX_DONE, RX_DONE, TIMEOUT, CRC_ERR → на DIO1
    uint16_t irq_mask = SX_IRQ_TX_DONE | SX_IRQ_RX_DONE |
                        SX_IRQ_TIMEOUT | SX_IRQ_CRC_ERR;
    sx1262_set_dio_irq(irq_mask, irq_mask, 0x0000, 0x0000);

    // Подключаем ISR на DIO1
    gpio_isr_handler_add(GPIO_MODULE_DIO1, dio1_isr_handler, NULL);

    module_test(2);

    module_debug();

    return ESP_OK;
}
