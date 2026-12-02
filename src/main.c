#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/logging/log.h>
#include <zephyr/input/input.h>

#include "zephyr/sleep.h"

#include "drivers/inverter/ig5a.h"

#include "panel.h"
#include "crusher.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);
int init();

#define CHAINBUS_RELAYS_COUNT 5
static const struct gpio_dt_spec chainbus_relays[] = {
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay0), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay1), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay2), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay3), gpios),
    GPIO_DT_SPEC_GET(DT_ALIAS(chainbus_relay4), gpios),
};


int main(void)
{
    if(init())
    {
        LOG_ERR("INIT FAILED!");
        return -1;
    }


    return 0;
}


int init(){
    int ret; 


    for (int i = 0; i < CHAINBUS_RELAYS_COUNT; i++) {
        if (!device_is_ready(chainbus_relays[i].port)) {
            LOG_ERR("Error: Chainbus relays device %s is not ready\n", chainbus_relays[i].port->name);
            return 1;
        }
        ret = gpio_pin_configure_dt(&chainbus_relays[i], GPIO_OUTPUT_ACTIVE);
        if (ret < 0) {
            LOG_ERR("Error %d: failed to configure Chainbus Relays pin %d\n", ret, chainbus_relays[i].pin);
            return 1;
        }
    }

    for(int i = 0; i<10; i++){
        //gpio_pin_set_dt(&chainbus_relays[0], 1);
        gpio_pin_toggle_dt(&chainbus_relays[0]);
        k_msleep(500);
    }
    


    if(init_panel()){
        return EINVAL;
    }


    if(init_crusher()){
        return 1;
    }

    crusher_start_thread();
    panel_start_thread();

    return 0;
}

