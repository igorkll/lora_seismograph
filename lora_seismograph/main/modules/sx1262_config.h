#pragma once

#define DISABLE_SEND false

#define MODULE_FREQ (1 * 1000 * 1000)

// GPIO не менялись, только переименованы под SX1262
#define GPIO_MODULE_DIO1  4    // было GDO0 — прерывание (IRQ)
#define GPIO_MODULE_CSN   5
#define GPIO_MODULE_SCK   6
#define GPIO_MODULE_MOSI  7
#define GPIO_MODULE_MISO  10
#define GPIO_MODULE_BUSY  3    // было GDO2 (unused) — теперь BUSY, обязателен!

#define GPIO_MODULE_RXEN  20
#define GPIO_MODULE_RST   21

#define SX_USE_TCXO 0
