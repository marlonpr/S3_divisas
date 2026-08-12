#pragma once

#include <stdint.h>

class Hub75Driver;

enum class ExchangePage : uint8_t {
    USD_BUY = 0,
    USD_SELL,
    EUR_BUY,
    EUR_SELL,
    COUNT
};

struct ExchangePrices {
    uint32_t usd_buy_x100;
    uint32_t usd_sell_x100;
    uint32_t eur_buy_x100;
    uint32_t eur_sell_x100;
};

bool exchange_prices_are_valid(const ExchangePrices& prices);

void exchange_display_start(Hub75Driver& driver,
                            uint32_t page_interval_ms = 3000);

bool exchange_display_set_prices(const ExchangePrices& prices);