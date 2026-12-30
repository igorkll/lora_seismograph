#pragma once

#define TASKS_STACK_SIZE (1024 * 8)

#define MODULE_DRIVER "sx1262.h"
#define IS_TRANSMITTER true

// ----------- TRANSMITTER
#define TRIGGER_GPIO 0
#define AUTO_RESEND_TIME 2000
#define TRIGGER_TIMEOUT 5000

#define DETECTOR_RESET_TIME 200
#define DETECTOR_DETECTS_MIN 20

// ----------- RECIVER
#define BUZZER_GPIO 0
#define LED_GPIO 1
