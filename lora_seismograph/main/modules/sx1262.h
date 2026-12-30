#pragma once

#include "anymodule.h"
#include "sx1262_config.h"
#include "sx1262_regs.h"
#include "esp_rom_sys.h"
#include <string.h>

// ============================================================
// Настройки по умолчанию (можно переопределить в sx1262_config.h)
// ============================================================
#ifndef GPIO_MODULE_RXEN
#define GPIO_MODULE_RXEN  -1     // пин RXEN модуля; без него приём нормально не работает
#endif
#ifndef GPIO_MODULE_RST
#define GPIO_MODULE_RST   -1     // пин RESET модуля (желательно подключить)
#endif
#ifndef SX_USE_TCXO
#define SX_USE_TCXO       0      // 1, если на модуле TCXO с питанием от DIO3
#endif
#ifndef SX_TX_POWER
#define SX_TX_POWER       0x12   // ~+10 дБм при PA_CONFIG ниже; 0x16 = +14 дБм
#endif

#define SX_REG_TX_CLAMP   0x08D8

static const char* TAG = "sx1262";

#define MAX_PAYLOAD 253
#define SPI SPI2_HOST
#define XFER_MAX 260

static spi_device_handle_t spi_handle;

static volatile bool recived = false;
static uint32_t timeout_ms = 5000;
static bool listening = false;   // true: после module_waitRecive() и до module_idle()

void module_waitRecive(void);

static DMA_ATTR uint8_t xfer_tx[XFER_MAX];
static DMA_ATTR uint8_t xfer_rx[XFER_MAX];

static void IRAM_ATTR dio1_isr_handler(void *arg) {
    recived = true;
}

// ============================================================
// Низкоуровневый SPI
// ============================================================

static esp_err_t sx1262_wait_busy(void) {
    // Обычно BUSY держится микросекунды: сначала ждём без переключения задач
    for (int i = 0; i < 100; i++) {
        if (gpio_get_level(GPIO_MODULE_BUSY) == 0) return ESP_OK;
        esp_rom_delay_us(10);
    }
    TickType_t start = xTaskGetTickCount();
    while (gpio_get_level(GPIO_MODULE_BUSY) == 1) {
        if ((xTaskGetTickCount() - start) > pdMS_TO_TICKS(1000)) {
            ESP_LOGW(TAG, "BUSY timeout");
            return ESP_ERR_TIMEOUT;
        }
        vTaskDelay(1);
    }
    return ESP_OK;
}

// Одна транзакция: len байт из xfer_tx, ответ в xfer_rx
static esp_err_t sx1262_xfer(size_t len) {
    esp_err_t err = sx1262_wait_busy();
    if (err != ESP_OK) return err;

    memset(xfer_rx, 0, len);
    spi_transaction_t trans = {
        .length = len * 8,
        .tx_buffer = xfer_tx,
        .rx_buffer = xfer_rx,
    };
    return spi_device_polling_transmit(spi_handle, &trans);
}

static esp_err_t sx1262_cmd(uint8_t opcode, const uint8_t *params, size_t len) {
    if (len + 1 > XFER_MAX) return ESP_ERR_INVALID_SIZE;
    xfer_tx[0] = opcode;
    if (params && len > 0) memcpy(xfer_tx + 1, params, len);

    esp_err_t err = sx1262_xfer(len + 1);
    if (err != ESP_OK) ESP_LOGE(TAG, "cmd 0x%02X failed: %s", opcode, esp_err_to_name(err));
    return err;
}

// Команды чтения: opcode, затем байт статуса, затем данные
static esp_err_t sx1262_get(uint8_t opcode, uint8_t *out, size_t len) {
    memset(out, 0, len);
    if (len + 2 > XFER_MAX) return ESP_ERR_INVALID_SIZE;
    memset(xfer_tx, 0, len + 2);
    xfer_tx[0] = opcode;

    esp_err_t err = sx1262_xfer(len + 2);
    if (err == ESP_OK) memcpy(out, xfer_rx + 2, len);
    return err;
}

static uint8_t sx1262_get_status(void) {
    xfer_tx[0] = SX_CMD_GET_STATUS;
    xfer_tx[1] = 0x00;
    if (sx1262_xfer(2) != ESP_OK) return 0;
    return xfer_rx[1];
}

static uint16_t sx1262_get_irq(void) {
    uint8_t r[2];
    sx1262_get(SX_CMD_GET_IRQ_STATUS, r, 2);
    return ((uint16_t)r[0] << 8) | r[1];
}

static uint16_t sx1262_get_errors(void) {
    uint8_t r[2];
    sx1262_get(SX_CMD_GET_DEVICE_ERRORS, r, 2);
    return ((uint16_t)r[0] << 8) | r[1];
}

static void sx1262_clear_irq(uint16_t mask) {
    uint8_t p[2] = { (uint8_t)(mask >> 8), (uint8_t)(mask & 0xFF) };
    sx1262_cmd(SX_CMD_CLEAR_IRQ_STATUS, p, 2);
}

static void clear_device_errors(void) {
    uint8_t p[2] = { 0x00, 0x00 };
    sx1262_cmd(SX_CMD_CLEAR_DEVICE_ERRORS, p, 2);
}

static uint8_t sx1262_read_reg(uint16_t addr) {
    memset(xfer_tx, 0, 5);
    xfer_tx[0] = SX_CMD_READ_REG;
    xfer_tx[1] = (uint8_t)(addr >> 8);
    xfer_tx[2] = (uint8_t)(addr & 0xFF);
    if (sx1262_xfer(5) != ESP_OK) return 0;
    return xfer_rx[4];
}

static void sx1262_write_reg(uint16_t addr, uint8_t value) {
    uint8_t p[3] = { (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFF), value };
    sx1262_cmd(SX_CMD_WRITE_REG, p, 3);
}

static esp_err_t sx1262_write_buffer(uint8_t offset, const uint8_t *data, size_t len) {
    if (len + 2 > XFER_MAX) return ESP_ERR_INVALID_SIZE;
    xfer_tx[0] = SX_CMD_WRITE_BUFFER;
    xfer_tx[1] = offset;
    memcpy(xfer_tx + 2, data, len);
    return sx1262_xfer(len + 2);
}

static esp_err_t sx1262_read_buffer(uint8_t offset, uint8_t *data, size_t len) {
    if (len + 3 > XFER_MAX) return ESP_ERR_INVALID_SIZE;
    memset(xfer_tx, 0, len + 3);
    xfer_tx[0] = SX_CMD_READ_BUFFER;
    xfer_tx[1] = offset;

    esp_err_t err = sx1262_xfer(len + 3);
    if (err == ESP_OK) memcpy(data, xfer_rx + 3, len);
    return err;
}

static void sx1262_set_standby(uint8_t mode) {
    sx1262_cmd(SX_CMD_SET_STANDBY, &mode, 1);
}

static void sx1262_set_packet_params(uint8_t payload_len) {
    uint8_t p[6] = {
        0x00, 0x08,     // преамбула 8
        0x00,           // explicit header
        payload_len,
        0x01,           // CRC on
        0x00,           // standard IQ
    };
    sx1262_cmd(SX_CMD_SET_PACKET_PARAMS, p, 6);
}

static void sx1262_set_frequency(uint32_t freq_hz) {
    // FRF = freq * 2^25 / 32e6
    uint32_t frf = (uint32_t)((uint64_t)freq_hz * 33554432ULL / 32000000ULL);
    uint8_t p[4] = {
        (uint8_t)(frf >> 24), (uint8_t)(frf >> 16),
        (uint8_t)(frf >> 8),  (uint8_t)(frf & 0xFF),
    };
    sx1262_cmd(SX_CMD_SET_RF_FREQUENCY, p, 4);
}

static void sx1262_rxen(int level) {
#if GPIO_MODULE_RXEN >= 0
    gpio_set_level(GPIO_MODULE_RXEN, level);
#else
    (void)level;
#endif
}

static void sx1262_dump(const char *where) {
    ESP_LOGE(TAG, "%s: status=0x%02X irq=0x%04X errors=0x%04X DIO1=%d BUSY=%d",
             where, sx1262_get_status(), sx1262_get_irq(), sx1262_get_errors(),
             gpio_get_level(GPIO_MODULE_DIO1), gpio_get_level(GPIO_MODULE_BUSY));
}

// Будит спящий чип фронтом NSS, не дожидаясь BUSY (во сне он всегда высокий)
static void sx1262_wake(void) {
    uint8_t wake[2] = { SX_CMD_GET_STATUS, 0x00 };
    spi_transaction_t t = { .length = 16, .tx_buffer = wake };
    spi_device_polling_transmit(spi_handle, &t);
    vTaskDelay(2);
}

// Перебирает варианты генератора и регулятора и печатает, какой запускается.
// Cold sleep сбрасывает настройки чипа, поэтому пин RESET не нужен.
static void sx1262_probe(void) {
    static const int volts[] = { -1, 0x00, 0x02, 0x04, 0x06 };   // -1 = кварц
    static const char *names[] = { "XTAL", "TCXO 1.6V", "TCXO 1.8V", "TCXO 2.4V", "TCXO 3.0V" };

    // Проверка чтения по SPI: после сброса здесь должно быть 14 24
    ESP_LOGI(TAG, "sync word regs: %02X %02X",
             sx1262_read_reg(0x0740), sx1262_read_reg(0x0741));

    for (uint8_t reg = 0; reg <= 1; reg++) {
        for (int i = 0; i < 5; i++) {
            uint8_t cold = 0x00;
            sx1262_cmd(SX_CMD_SET_SLEEP, &cold, 1);
            vTaskDelay(2);
            sx1262_wake();

            sx1262_set_standby(SX_STDBY_RC);
            sx1262_cmd(SX_CMD_SET_REGULATOR_MODE, &reg, 1);
            if (volts[i] >= 0) {
                uint8_t tcxo[4] = { (uint8_t)volts[i], 0x00, 0x02, 0x80 };   // 10 мс
                sx1262_cmd(SX_CMD_SET_DIO3_AS_TCXO_CTRL, tcxo, 4);
            }
            clear_device_errors();
            uint8_t cal = 0x7F;
            sx1262_cmd(SX_CMD_CALIBRATE, &cal, 1);
            sx1262_set_standby(SX_STDBY_XOSC);
            vTaskDelay(3);

            ESP_LOGI(TAG, "probe %s, %s: status=0x%02X errors=0x%04X",
                     reg ? "DC-DC" : "LDO", names[i],
                     sx1262_get_status(), sx1262_get_errors());
        }
    }
    sx1262_set_standby(SX_STDBY_RC);
}

// ============================================================
// Инициализация периферии
// ============================================================

static esp_err_t init_module_spi(void) {
    spi_bus_config_t buscfg = {
        .miso_io_num = GPIO_MODULE_MISO,
        .mosi_io_num = GPIO_MODULE_MOSI,
        .sclk_io_num = GPIO_MODULE_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 300
    };
    esp_err_t err = spi_bus_initialize(SPI, &buscfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) return err;

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = MODULE_FREQ,
        .mode = 0,
        .spics_io_num = GPIO_MODULE_CSN,
        .queue_size = 1,
    };
    return spi_bus_add_device(SPI, &devcfg, &spi_handle);
}

static void init_module_pins(void) {
    gpio_config_t busy_conf = {
        .pin_bit_mask = (1ULL << GPIO_MODULE_BUSY),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&busy_conf);

    gpio_config_t dio1_conf = {
        .pin_bit_mask = (1ULL << GPIO_MODULE_DIO1),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_POSEDGE
    };
    gpio_config(&dio1_conf);

#if GPIO_MODULE_RXEN >= 0
    gpio_reset_pin(GPIO_MODULE_RXEN);
    gpio_set_direction(GPIO_MODULE_RXEN, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_MODULE_RXEN, 0);
#endif

#if GPIO_MODULE_RST >= 0
    gpio_reset_pin(GPIO_MODULE_RST);
    gpio_set_direction(GPIO_MODULE_RST, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_MODULE_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(GPIO_MODULE_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(20));
#endif
}

// ============================================================
// Публичные функции (те же имена)
// ============================================================

static esp_err_t sx1262_transmit(const uint8_t *data, size_t len) {
    if (DISABLE_SEND) {
        ESP_LOGE(TAG, "sending disabled in driver config");
        return ESP_OK;
    }

    if (!data || len == 0 || len > MAX_PAYLOAD) {
        ESP_LOGE(TAG, "module_send: invalid len=%zu", len);
        return ESP_ERR_INVALID_ARG;
    }

    sx1262_set_standby(SX_STDBY_RC);
    sx1262_rxen(0);
    clear_device_errors();
    sx1262_clear_irq(SX_IRQ_ALL);
    recived = false;

    esp_err_t err = sx1262_write_buffer(0, data, len);
    if (err != ESP_OK) return err;

    sx1262_set_packet_params((uint8_t)len);

    // Аппаратный таймаут чипа, единица 15.625 мкс
    uint32_t ticks = timeout_ms * 64;
    uint8_t tx_timeout[3] = {
        (uint8_t)(ticks >> 16), (uint8_t)(ticks >> 8), (uint8_t)(ticks & 0xFF)
    };
    err = sx1262_cmd(SX_CMD_SET_TX, tx_timeout, 3);
    if (err != ESP_OK) return err;

    TickType_t start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(timeout_ms + 500)) {
        // уровень DIO1 проверяем на случай, если прерывание не дошло
        if (recived || gpio_get_level(GPIO_MODULE_DIO1)) {
            if (!recived) ESP_LOGW(TAG, "DIO1 high, but ISR did not fire");
            recived = false;
            uint16_t irq = sx1262_get_irq();
            sx1262_clear_irq(SX_IRQ_ALL);
            if (irq & SX_IRQ_TX_DONE) {
                ESP_LOGI(TAG, "TX done: %zu bytes", len);
                return ESP_OK;
            }
            ESP_LOGE(TAG, "TX failed, irq=0x%04X", irq);
            return (irq & SX_IRQ_TIMEOUT) ? ESP_ERR_TIMEOUT : ESP_FAIL;
        }
        vTaskDelay(1);
    }

    sx1262_dump("TX no DIO1");
    sx1262_set_standby(SX_STDBY_RC);
    return ESP_ERR_TIMEOUT;
}

esp_err_t module_send(const uint8_t *data, size_t len) {
    esp_err_t err = sx1262_transmit(data, len);
    if (listening) module_waitRecive();   // вернуться в приём при любом исходе
    return err;
}

void module_waitRecive() {
    listening = true;
    sx1262_set_standby(SX_STDBY_RC);
    sx1262_clear_irq(SX_IRQ_ALL);
    recived = false;

    sx1262_set_packet_params(0xFF);   // максимум принимаемой длины
    sx1262_rxen(1);

    // Непрерывный приём: чип остаётся в RX после любого пакета
    uint8_t rx_params[3] = { 0xFF, 0xFF, 0xFF };
    sx1262_cmd(SX_CMD_SET_RX, rx_params, 3);
}

bool module_isRecived() {
    // уровень DIO1 проверяем на случай пропущенного фронта
    return recived || (listening && gpio_get_level(GPIO_MODULE_DIO1));
}

esp_err_t module_receive(uint8_t *buffer, size_t max_len, size_t *out_len) {
    if (!buffer || !out_len) return ESP_ERR_INVALID_ARG;
    *out_len = 0;
    recived = false;

    uint16_t irq = sx1262_get_irq();
    sx1262_clear_irq(SX_IRQ_ALL);

    if (irq & (SX_IRQ_CRC_ERR | SX_IRQ_HEADER_ERR)) {
        ESP_LOGW(TAG, "RX CRC/header error, irq=0x%04X", irq);
        return ESP_FAIL;
    }
    if (!(irq & SX_IRQ_RX_DONE)) {
        ESP_LOGW(TAG, "RX_DONE not set, irq=0x%04X", irq);
        return ESP_FAIL;
    }

    uint8_t st[2];   // длина, начало
    esp_err_t err = sx1262_get(SX_CMD_GET_RX_BUFFER_STATUS, st, 2);
    if (err != ESP_OK) return err;

    uint8_t pkt_len = st[0];
    if (pkt_len == 0 || pkt_len > max_len) {
        ESP_LOGW(TAG, "module_receive: bad len=%u (max=%zu)", pkt_len, max_len);
        return ESP_FAIL;
    }

    err = sx1262_read_buffer(st[1], buffer, pkt_len);
    if (err != ESP_OK) return err;

    uint8_t ps[3];   // RssiPkt, SnrPkt, SignalRssiPkt
    sx1262_get(SX_CMD_GET_PACKET_STATUS, ps, 3);
    float rssi = -(float)ps[0] / 2.0f;
    float snr  = (float)(int8_t)ps[1] / 4.0f;

    *out_len = pkt_len;
    ESP_LOGI(TAG, "RX %u bytes RSSI=%.1f SNR=%.1f", pkt_len, rssi, snr);
    return ESP_OK;
}

esp_err_t module_idle() {
    listening = false;
    sx1262_set_standby(SX_STDBY_RC);
    sx1262_rxen(0);
    return ESP_OK;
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
    init_module_pins();
    esp_err_t err = init_module_spi();
    if (err != ESP_OK) return err;

    sx1262_wake();   // чип мог остаться в sleep с прошлого запуска
    err = sx1262_wait_busy();
    if (err != ESP_OK) return err;
    sx1262_set_standby(SX_STDBY_RC);

    uint8_t status = sx1262_get_status();
    if (status == 0x00 || status == 0xFF) {
        ESP_LOGE(TAG, "no answer from chip (status=0x%02X), check wiring", status);
        return ESP_ERR_NOT_FOUND;
    }

    uint8_t reg_mode = 0x01;   // DC-DC; если не стартует, попробуйте 0x00 (LDO)
    sx1262_cmd(SX_CMD_SET_REGULATOR_MODE, &reg_mode, 1);

#if SX_USE_TCXO
    uint8_t tcxo[4] = { 0x02, 0x00, 0x01, 0x40 };   // 1.8 В, 5 мс
    sx1262_cmd(SX_CMD_SET_DIO3_AS_TCXO_CTRL, tcxo, 4);
#endif

    clear_device_errors();
    uint8_t cal_param = 0x7F;
    sx1262_cmd(SX_CMD_CALIBRATE, &cal_param, 1);

    uint8_t cal_img[2] = { 0x6B, 0x6F };   // 430-440 МГц
    sx1262_cmd(SX_CMD_CALIBRATE_IMAGE, cal_img, 2);

    uint8_t dio2_rf = 0x01;    // DIO2 -> TXEN
    sx1262_cmd(SX_CMD_SET_DIO2_AS_RF_SWITCH, &dio2_rf, 1);

    uint8_t pkt_type = SX_PKT_TYPE_LORA;
    sx1262_cmd(SX_CMD_SET_PACKET_TYPE, &pkt_type, 1);

    sx1262_set_frequency(433920000);

    // errata 15.2: защита PA при плохом согласовании антенны
    sx1262_write_reg(SX_REG_TX_CLAMP, sx1262_read_reg(SX_REG_TX_CLAMP) | 0x1E);

    uint8_t pa_config[4] = { 0x02, 0x02, 0x00, 0x01 };
    sx1262_cmd(SX_CMD_SET_PA_CONFIG, pa_config, 4);

    uint8_t tx_params[2] = { SX_TX_POWER, 0x04 };   // ramp 200 мкс
    sx1262_cmd(SX_CMD_SET_TX_PARAMS, tx_params, 2);

    uint8_t buf_base[2] = { 0x00, 0x00 };
    sx1262_cmd(SX_CMD_SET_BUFFER_BASE_ADDRESS, buf_base, 2);

    // SF10, BW125, CR4/5, LDRO off
    uint8_t mod_params[4] = { SX_LORA_SF10, SX_LORA_BW_125, SX_LORA_CR_4_5, 0x00 };
    sx1262_cmd(SX_CMD_SET_MODULATION_PARAMS, mod_params, 4);

    sx1262_set_packet_params(0xFF);

    uint16_t irq_mask = SX_IRQ_TX_DONE | SX_IRQ_RX_DONE | SX_IRQ_TIMEOUT |
                        SX_IRQ_CRC_ERR | SX_IRQ_HEADER_ERR;
    uint8_t irq_params[8] = {
        (uint8_t)(irq_mask >> 8), (uint8_t)(irq_mask & 0xFF),
        (uint8_t)(irq_mask >> 8), (uint8_t)(irq_mask & 0xFF),   // DIO1
        0, 0, 0, 0,
    };
    sx1262_cmd(SX_CMD_SET_DIO_IRQ_PARAMS, irq_params, 8);
    sx1262_clear_irq(SX_IRQ_ALL);

    // gpio_install_isr_service() уже вызван до module_init()
    err = gpio_isr_handler_add(GPIO_MODULE_DIO1, dio1_isr_handler, NULL);
    if (err != ESP_OK) return err;

    uint16_t errors = sx1262_get_errors();
    if (errors) {
        ESP_LOGE(TAG, "init: device errors=0x%04X", errors);
        sx1262_probe();
        return ESP_FAIL;
    }

    module_debug();
    return ESP_OK;
}