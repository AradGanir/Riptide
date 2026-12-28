//
// Created by Arad Ganir on 12/23/26.
//

#ifndef RIPTIDE_NOISE_TRADER_H
#define RIPTIDE_NOISE_TRADER_H
#include <random>
#include <unordered_map>
#include "riptide/types.h"
#include "riptide/orderbook.h"

class NoiseTrader {
public:
    explicit NoiseTrader(unsigned seed);
    Order nextOrder(const OrderBook& orderBook, OrderId orderId);
    void onEvent(const Event& event, const TimeStep step);
    OrderId cancelRandomOrder(const OrderBook& orderBook);

    bool emptyIdStore() { return idStore.empty(); }

private:
    Side randomSide();
    OrderType randomOrderType();
    Price generateNaivePrice(const OrderBook& orderBook);
    Quantity randomQuantity();

    std::mt19937 rng;
    std::bernoulli_distribution coinFlip{0.5};

    std::discrete_distribution<int> orderTypeDistribution{{5, 90, 5}}; // Market : Limit : IOC
    std::uniform_int_distribution<int> orderQuantityDistribution{1, 10}; // Between 1 and 10 Qty of order

    std::unordered_map<OrderId, Quantity> idStore;
};

#endif //RIPTIDE_NOISE_TRADER_H
