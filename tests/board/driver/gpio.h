#pragma once
#include "esp_err.h"
#include <stdint.h>
enum gpio_num_t { GPIO_NUM_4=4, GPIO_NUM_5, GPIO_NUM_6, GPIO_NUM_7,
                  GPIO_NUM_15=15, GPIO_NUM_16, GPIO_NUM_17, GPIO_NUM_18 };
enum gpio_mode_t { GPIO_MODE_INPUT, GPIO_MODE_OUTPUT };
struct gpio_config_t { uint64_t pin_bit_mask; gpio_mode_t mode; };
int gpio_config(const gpio_config_t *);
int gpio_set_level(gpio_num_t, int);
int gpio_get_level(gpio_num_t);
