#include "exchange_display.h"

#include <stdio.h>

#include "font20x30.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "hub75.h"
#include "led_panel.h"
#include "logo.h"


namespace {
	
	
	static void draw_decimal_point(Hub75Driver& driver,
	                               int x,
	                               int y,
	                               uint8_t r,
	                               uint8_t g,
	                               uint8_t b)
	{
	    constexpr int DOT_WIDTH  = 4;
	    constexpr int DOT_HEIGHT = 4;

	    for (int py = 0; py < DOT_HEIGHT; ++py) {
	        for (int px = 0; px < DOT_WIDTH; ++px) {
	            driver.set_pixel(
	                x + px,
	                y + py,
	                r,
	                g,
	                b
	            );
	        }
	    }
	}

	static int draw_price_20x30(Hub75Driver& driver,
	                            int x,
	                            int y,
	                            uint32_t price_x100,
	                            uint8_t r,
	                            uint8_t g,
	                            uint8_t b)
	{
	    const uint32_t integer_part = price_x100 / 100U;
	    const uint32_t decimal_part = price_x100 % 100U;

	    /*
	     * uint32_t maximum:
	     * 4294967295 = 10 characters plus '\0'
	     */
	    char integer_text[12] = {};
	    char decimal_text[3] = {};

	    const int integer_result = snprintf(
	        integer_text,
	        sizeof(integer_text),
	        "%lu",
	        static_cast<unsigned long>(integer_part)
	    );

	    if (integer_result < 0 ||
	        integer_result >= static_cast<int>(sizeof(integer_text))) {
	        return x;
	    }

	    const int decimal_result = snprintf(
	        decimal_text,
	        sizeof(decimal_text),
	        "%02lu",
	        static_cast<unsigned long>(decimal_part)
	    );

	    if (decimal_result < 0 ||
	        decimal_result >= static_cast<int>(sizeof(decimal_text))) {
	        return x;
	    }

	    int cursor_x = draw_string_20x30(
	        driver,
	        x,
	        y,
	        integer_text,
	        r,
	        g,
	        b,
	        false,
	        0,
	        0,
	        0
	    );

	    cursor_x -= FONT20x30_SPACING;

	    constexpr int DOT_WIDTH        = 4;
	    constexpr int DOT_LEFT_MARGIN  = 3;
	    constexpr int DOT_RIGHT_MARGIN = 4;

	    const int dot_x = cursor_x + DOT_LEFT_MARGIN;
	    const int dot_y = y + FONT20x30_CHAR_H - 5;

	    draw_decimal_point(
	        driver,
	        dot_x,
	        dot_y,
	        r,
	        g,
	        b
	    );

	    cursor_x =
	        dot_x +
	        DOT_WIDTH +
	        DOT_RIGHT_MARGIN;

	    return draw_string_20x30(
	        driver,
	        cursor_x,
	        y,
	        decimal_text,
	        r,
	        g,
	        b,
	        false,
	        0,
	        0,
	        0
	    );
	}	

constexpr int DISPLAY_WIDTH  = 192;
constexpr int DISPLAY_HEIGHT = 64;

constexpr int CONTENT_Y = 17;
constexpr int LOGO_X    = 10;
constexpr int ACTION_X  = 52;
constexpr int PRICE_X   = 81;

constexpr uint8_t ACTION_R = 0;
constexpr uint8_t ACTION_G = 255;
constexpr uint8_t ACTION_B = 0;

constexpr uint8_t PRICE_R = 255;
constexpr uint8_t PRICE_G = 255;
constexpr uint8_t PRICE_B = 255;

constexpr ExchangePrices DEFAULT_PRICES = {
    .usd_buy_x100  = 1735,
    .usd_sell_x100 = 1889,
    .eur_buy_x100  = 2015,
    .eur_sell_x100 = 2280,
};

struct DisplayTaskContext {
    Hub75Driver* driver;
    uint32_t page_interval_ms;
};

static QueueHandle_t s_prices_queue = nullptr;
static DisplayTaskContext s_task_context = {};

uint32_t get_page_price(const ExchangePrices& prices,
                        ExchangePage page)
{
    switch (page) {
        case ExchangePage::USD_BUY:
            return prices.usd_buy_x100;

        case ExchangePage::USD_SELL:
            return prices.usd_sell_x100;

        case ExchangePage::EUR_BUY:
            return prices.eur_buy_x100;

        case ExchangePage::EUR_SELL:
            return prices.eur_sell_x100;

        default:
            return 0;
    }
}

bool page_is_euro(ExchangePage page)
{
    return page == ExchangePage::EUR_BUY ||
           page == ExchangePage::EUR_SELL;
}

bool page_is_sell(ExchangePage page)
{
    return page == ExchangePage::USD_SELL ||
           page == ExchangePage::EUR_SELL;
}

ExchangePage next_page(ExchangePage page)
{
    uint8_t value = static_cast<uint8_t>(page);
    value++;

    if (value >= static_cast<uint8_t>(ExchangePage::COUNT)) {
        value = 0;
    }

    return static_cast<ExchangePage>(value);
}



void render_exchange_page(Hub75Driver& driver,
                          ExchangePage page,
                          const ExchangePrices& prices)
{
    char action_text[2] = {
        page_is_sell(page) ? 'V' : 'C',
        '\0'
    };

    driver.clear();

    if (page_is_euro(page)) {
        draw_bitmap_rgb32(
            driver,
            LOGO_X,
            CONTENT_Y,
            logo_bitmap_3,
            LOGO_WIDTH_3,
            LOGO_HEIGHT_3
        );
    } else {
        draw_bitmap_rgb32(
            driver,
            LOGO_X,
            CONTENT_Y,
            logo_bitmap,
            LOGO_WIDTH,
            LOGO_HEIGHT
        );
    }

    draw_string_20x30(
        driver,
        ACTION_X,
        CONTENT_Y,
        action_text,
        ACTION_R,
        ACTION_G,
        ACTION_B,
        false,
        0,
        0,
        0
    );

    draw_price_20x30(
        driver,
        PRICE_X,
        CONTENT_Y,
        get_page_price(prices, page),
        PRICE_R,
        PRICE_G,
        PRICE_B
    );

    driver.flip_buffer();
}

void exchange_display_task(void* parameter)
{
    auto* context = static_cast<DisplayTaskContext*>(parameter);

    if (!context || !context->driver) {
        vTaskDelete(nullptr);
        return;
    }

    ExchangePrices current_prices = DEFAULT_PRICES;
    ExchangePage current_page = ExchangePage::USD_BUY;

    /*
     * Obtain the initial queued value, if one exists.
     */
    ExchangePrices received_prices = {};

    if (xQueueReceive(
            s_prices_queue,
            &received_prices,
            0
        ) == pdTRUE) {
        current_prices = received_prices;
    }

    for (;;) {
        render_exchange_page(
            *context->driver,
            current_page,
            current_prices
        );

        /*
         * Wait for either:
         *
         * 1. A new set of exchange prices.
         * 2. The page interval to expire.
         *
         * A price update redraws the current page immediately.
         * A timeout advances to the next page.
         */
        if (xQueueReceive(
                s_prices_queue,
                &received_prices,
                pdMS_TO_TICKS(context->page_interval_ms)
            ) == pdTRUE) {
            current_prices = received_prices;
        } else {
            current_page = next_page(current_page);
        }
    }
}

} // namespace

bool exchange_prices_are_valid(const ExchangePrices& prices)
{
    /*
     * A 20-pixel-wide font and the existing x positions are intended
     * for prices no wider than XX.XX.
     */
    constexpr uint32_t MAX_DISPLAY_PRICE_X100 = 9999;

    if (prices.usd_buy_x100 > MAX_DISPLAY_PRICE_X100 ||
        prices.usd_sell_x100 > MAX_DISPLAY_PRICE_X100 ||
        prices.eur_buy_x100 > MAX_DISPLAY_PRICE_X100 ||
        prices.eur_sell_x100 > MAX_DISPLAY_PRICE_X100) {
        return false;
    }

    /*
     * Optional exchange-board rule: sell should normally be greater
     * than or equal to buy.
     */
    if (prices.usd_sell_x100 < prices.usd_buy_x100 ||
        prices.eur_sell_x100 < prices.eur_buy_x100) {
        return false;
    }

    return true;
}

bool exchange_display_set_prices(const ExchangePrices& prices)
{
    if (!s_prices_queue) {
        return false;
    }

    if (!exchange_prices_are_valid(prices)) {
        return false;
    }

    /*
     * Queue length is one, so overwrite keeps only the newest complete
     * price set. The display never renders a mixture of old and new data.
     */
    return xQueueOverwrite(
        s_prices_queue,
        &prices
    ) == pdPASS;
}

void exchange_display_start(Hub75Driver& driver,
                            uint32_t page_interval_ms)
{
    if (s_prices_queue) {
        return;
    }

    if (page_interval_ms < 250) {
        page_interval_ms = 250;
    }

    s_prices_queue = xQueueCreate(
        1,
        sizeof(ExchangePrices)
    );

    configASSERT(s_prices_queue != nullptr);

    ExchangePrices initial_prices = DEFAULT_PRICES;

    xQueueOverwrite(
        s_prices_queue,
        &initial_prices
    );

    s_task_context.driver = &driver;
    s_task_context.page_interval_ms = page_interval_ms;

    BaseType_t result = xTaskCreate(
        exchange_display_task,
        "exchange_display",
        4096,
        &s_task_context,
        5,
        nullptr
    );

    configASSERT(result == pdPASS);
}