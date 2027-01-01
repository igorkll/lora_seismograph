#include "main.h"
#include <nvs_flash.h>
#include <nvs.h>
#include <esp_vfs_dev.h>
#include <driver/usb_serial_jtag.h>
#include <driver/usb_serial_jtag_vfs.h>
#include "modules/anymodule.h"

static const char* TAG = "lora_seismograph";

static const uint8_t trigger_signal[] = {42, 55, 11, 98, 27, 44, 17, 100};
static const uint8_t trigger_signal_len = 8;

static const uint8_t accept_signal[] = {7, 133, 64, 2, 201, 88, 150, 39};
static const uint8_t accept_signal_len = 8;

static time_t get_time() {
    return esp_timer_get_time() / 1000;
}

// ------------------------------ reciver

static bool recived_flag = false;

static void signal_recived_task(void* ptr) {
    for (size_t index = 0; index < 25; index++) {
        gpio_set_level(BUZZER_GPIO, 1);
        gpio_set_level(LED_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(100));

        gpio_set_level(BUZZER_GPIO, 0);
        gpio_set_level(LED_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    gpio_set_level(BUZZER_GPIO, 0);
    gpio_set_level(LED_GPIO, 0);
    
    recived_flag = false;
    vTaskDelete(NULL);
}

static void signal_recived() {
    ESP_LOGI(TAG, "reciver: signal recived");

    if (recived_flag) return;
    recived_flag = true;

    xTaskCreate(signal_recived_task, NULL, TASKS_STACK_SIZE, NULL, 8, NULL);
}

static void reciver() {
    ESP_LOGI(TAG, "reciver: started");

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BUZZER_GPIO) | (1ULL << LED_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLDOWN_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE
    };
    gpio_config(&io_conf);

    module_waitRecive();
    while (true) {
        if (module_isRecived()) {
            uint8_t buff[trigger_signal_len] = {};
            size_t  len;

            esp_err_t result = module_receive(buff, trigger_signal_len, &len);
            if (result == ESP_OK) {
                if (len == trigger_signal_len && memcmp(trigger_signal, buff, trigger_signal_len) == 0) {
                    signal_recived();

                    vTaskDelay(pdMS_TO_TICKS(100));
                    ESP_ERROR_CHECK(module_send(accept_signal, accept_signal_len));
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// ------------------------------ transmitter

static bool waitAccept = false;
static time_t waitAcceptTime = 0;

static volatile bool triggered = false;
static volatile int triggered_count = 0;

static volatile int detector_counter = 0;
static volatile time_t last_detect_time = 0;

static bool last_triggered_time_en = false;
static time_t last_triggered_time = 0;

int detector_detects_min;

static void IRAM_ATTR trigger_isr_handler(void *arg) {
    time_t ctime = get_time();
    if (ctime - last_detect_time >= DETECTOR_RESET_TIME) detector_counter = 0;
    last_detect_time = ctime;

    detector_counter++;
    if (detector_counter >= detector_detects_min) {
        triggered_count = detector_counter;
        detector_counter = 0;
        triggered = true;
    }
}

static void write_detector_detects_min(int detector_detects_min) {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error (%s) opening NVS handle!", esp_err_to_name(err));
        return;
    }

    err = nvs_set_i32(nvs_handle, "ddm", detector_detects_min);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_i32 failed: %s (0x%x)", esp_err_to_name(err), err);
        nvs_close(nvs_handle);
        return;
    }

    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to commit detector_detects_min!");
    } else {
        ESP_LOGI(TAG, "detector_detects_min = %d saved", detector_detects_min);
    }

    nvs_close(nvs_handle);
}

static int read_detector_detects_min() {
    int32_t readed = DETECTOR_DETECTS_MIN;

    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("storage", NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Error (%s) opening NVS handle", esp_err_to_name(err));
        return readed;
    }

    err = nvs_get_i32(nvs_handle, "ddm", &readed);
    switch (err) {
        case ESP_OK:
            ESP_LOGI(TAG, "Read counter = %" PRId32, readed);
            break;
        case ESP_ERR_NVS_NOT_FOUND:
            ESP_LOGW(TAG, "The value is not initialized yet!");
            break;
        default:
            ESP_LOGE(TAG, "Error (%s) reading!", esp_err_to_name(err));
    }

    nvs_close(nvs_handle);

    return readed;
}

static void read_value_with_timeout() {
    char line[32];
    int pos = 0;
    TickType_t timeout_ticks = pdMS_TO_TICKS(10);

    while (pos < sizeof(line) - 1) {
        uint8_t c;
        int n = usb_serial_jtag_read_bytes(&c, 1, timeout_ticks);
        if (n <= 0 || c == '\n') {
            break;
        }
        line[pos++] = (char)c;
    }
    line[pos] = '\0';

    if (pos > 0) {
        detector_detects_min = strtol(line, NULL, 10);
        write_detector_detects_min(detector_detects_min);
    }
}

static void transmitter() {
    ESP_LOGI(TAG, "transmitter: started");

    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    usb_serial_jtag_driver_install(&cfg);
    usb_serial_jtag_vfs_use_driver();

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    detector_detects_min = read_detector_detects_min();
    ESP_LOGI(TAG, "detector_detects_min: %i", detector_detects_min);

    last_detect_time = get_time();

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << TRIGGER_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    gpio_config(&io_conf);
    gpio_isr_handler_add(TRIGGER_GPIO, trigger_isr_handler, NULL);

    while (true) {
        time_t ctime = get_time();

        if (triggered && last_triggered_time_en && ctime - last_triggered_time < TRIGGER_TIMEOUT) {
            ESP_LOGI(TAG, "transmitter: trigger skipped: %i, %lli", triggered_count, ctime - last_triggered_time);
            triggered = false;
        }

        if (triggered || (waitAccept && (ctime - waitAcceptTime > AUTO_RESEND_TIME))) {
            if (triggered) {
                ESP_LOGI(TAG, "transmitter: triggered: %i", triggered_count);

                last_triggered_time_en = true;
                last_triggered_time = last_detect_time;
            }
            triggered = false;

            ESP_LOGI(TAG, "transmitter: send trigger signal");
            ESP_ERROR_CHECK(module_send(trigger_signal, trigger_signal_len));
            module_waitRecive();
            
            waitAccept = true;
            waitAcceptTime = ctime;
        }

        if (waitAccept) {
            ESP_LOGI(TAG, "transmitter: wait accept");

            if (module_isRecived()) {
                uint8_t buff[accept_signal_len] = {};
                size_t  len;

                esp_err_t result = module_receive(buff, accept_signal_len, &len);
                if (result == ESP_OK) {
                    if (len == accept_signal_len && memcmp(accept_signal, buff, accept_signal_len) == 0) {
                        ESP_LOGI(TAG, "transmitter: accepted");
                        waitAccept = false;
                        module_idle();
                    }
                }
            }
        }

        read_value_with_timeout();

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void app_main() {
    gpio_install_isr_service(0);

    ESP_LOGI(TAG, "initing module...");
    ESP_ERROR_CHECK(module_init());
    ESP_LOGI(TAG, "module inited!");
    module_debug();

    if (IS_TRANSMITTER) {
        transmitter();
    } else {
        reciver();
    }
}

