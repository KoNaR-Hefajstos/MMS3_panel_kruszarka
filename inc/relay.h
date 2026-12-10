#ifndef RELAY_H
#define RELAY_H

#include <stdbool.h>
#include <stdint.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>

#define RELAY_COUNT 5
#define RELAY_MASK_ALL ((uint8_t)((1U << RELAY_COUNT) - 1U))

int init_relay(void);
void relay_start_thread(void);

int relay_set_mask(uint8_t mask);
int relay_set_channel(int channel, bool enabled);
int relay_all_off(void);

uint8_t relay_requested_mask(void);
uint8_t relay_applied_mask(void);
int relay_last_error(void);

#endif
