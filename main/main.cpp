#include <stdio.h>
#include "hub75.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "exchange_display.h"
#include "led_panel.h"


static const char* TAG = "MAIN";


// =============================== HUB75 GLOBAL OBJECTS ===============================

static Hub75Config config = make_config();
static Hub75Driver driver(config);

extern "C" void app_main(void)
{
    if (!driver.begin()) {
        printf("HUB75 driver initialization failed\n");
        return;
    }
	driver.set_brightness(255);

    exchange_display_start(driver, 3000);
}






