#include "relay.h"

#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(relay, LOG_LEVEL_INF);

#define RELAY_STACK_SIZE 1024
#define RELAY_PRIORITY 5
#define RELAY_RETRY_MS 1000

static const struct device *const relay_expander =
    DEVICE_DT_GET(DT_NODELABEL(expander2));

static const struct gpio_dt_spec relay_pins[] = {
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay0), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay1), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay2), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay3), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay4), gpios),
};

static atomic_t requested_mask;
static atomic_t applied_mask;
static atomic_t last_error;

K_SEM_DEFINE(relay_sem, 0, 1);

BUILD_ASSERT(ARRAY_SIZE(relay_pins) == RELAY_COUNT,
             "Relay pin count does not match RELAY_COUNT");

static void relay_apply(void)
{
    uint32_t requested = (uint32_t)atomic_get(&requested_mask);
    uint32_t applied = (uint32_t)atomic_get(&applied_mask);
    int ret;

    if (requested == applied && atomic_get(&last_error) == 0) {
        return;
    }

    ret = gpio_port_set_masked(relay_expander, RELAY_MASK_ALL, requested);
    if (ret < 0) {
        atomic_set(&last_error, ret);
        LOG_ERR("Failed to set relay mask 0x%02x: %d", requested, ret);
        return;
    }

    atomic_set(&applied_mask, requested);
    atomic_set(&last_error, 0);
}

int init_relay(void)
{
    int ret;

    if (!device_is_ready(relay_expander)) {
        LOG_ERR("Relay expander %s is not ready", relay_expander->name);
        return -ENODEV;
    }

    for (int i = 0; i < RELAY_COUNT; i++) {
        if (!device_is_ready(relay_pins[i].port)) {
            LOG_ERR("Relay device %s is not ready", relay_pins[i].port->name);
            return -ENODEV;
        }

        ret = gpio_pin_configure_dt(&relay_pins[i], GPIO_OUTPUT_INACTIVE);
        if (ret < 0) {
            LOG_ERR("Failed to configure relay pin %d: %d",
                    relay_pins[i].pin, ret);
            return ret;
        }
    }

    atomic_set(&requested_mask, 0);
    atomic_set(&applied_mask, 0);
    atomic_set(&last_error, 0);

    ret = gpio_port_set_masked(relay_expander, RELAY_MASK_ALL, 0);
    if (ret < 0) {
        LOG_ERR("Failed to turn all relays off: %d", ret);
        return ret;
    }

    return 0;
}

void relay_thread(void *arg1, void *arg2, void *arg3)
{
    ARG_UNUSED(arg1);
    ARG_UNUSED(arg2);
    ARG_UNUSED(arg3);

    while (1) {
        if (atomic_get(&last_error) != 0) {
            (void)k_sem_take(&relay_sem, K_MSEC(RELAY_RETRY_MS));
        } else {
            (void)k_sem_take(&relay_sem, K_FOREVER);
        }
        relay_apply();
    }
}

K_THREAD_DEFINE(
    relay_tid,
    RELAY_STACK_SIZE,
    relay_thread,
    NULL,
    NULL,
    NULL,
    RELAY_PRIORITY,
    0,
    K_TICKS_FOREVER
);

void relay_start_thread(void)
{
    k_thread_start(relay_tid);
}

int relay_set_mask(uint8_t mask)
{
    if ((mask & ~RELAY_MASK_ALL) != 0U) {
        return -EINVAL;
    }

    atomic_set(&requested_mask, mask);
    k_sem_give(&relay_sem);
    return 0;
}

int relay_set_channel(int channel, bool enabled)
{
    atomic_val_t current;
    uint32_t bit;

    if (channel < 0 || channel >= RELAY_COUNT) {
        return -EINVAL;
    }

    bit = BIT(channel);
    current = atomic_get(&requested_mask);

    for (;;) {
        atomic_val_t next = enabled ? (current | (atomic_val_t)bit)
                                    : (current & (atomic_val_t)~bit);

        if (atomic_cas(&requested_mask, current, next)) {
            break;
        }

        current = atomic_get(&requested_mask);
    }

    k_sem_give(&relay_sem);
    return 0;
}

int relay_all_off(void)
{
    return relay_set_mask(0);
}

uint8_t relay_requested_mask(void)
{
    return (uint8_t)atomic_get(&requested_mask);
}

uint8_t relay_applied_mask(void)
{
    return (uint8_t)atomic_get(&applied_mask);
}

int relay_last_error(void)
{
    return (int)atomic_get(&last_error);
}
