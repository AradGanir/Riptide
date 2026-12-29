//
// Created by Arad Ganir on 12/28/26.
//

#ifndef RIPTIDE_NOISETRADER_H
#define RIPTIDE_NOISETRADER_H

#include <random>
#include "riptide/trader.h"

class NoiseTrader : public Trader {
public:
    NoiseTrader(Exchange& exchange, unsigned seed) : Trader{exchange}, rng{seed}, actionRng{seed} {}
    void act() override;
private:
    OrderId pickRandomOrder();

    Side randomSide();
    OrderType randomOrderType();
    Price generateNaivePrice();
    Quantity randomQuantity();

    void onPrivate(const PrivateMessage& message) override;
    void onPublic(const PublicMessage& message) override;

    std::mt19937 rng;
    std::mt19937 actionRng; // Only for the choice between a new order and a cancel
    std::bernoulli_distribution coinFlip{0.5};

    std::discrete_distribution<int> orderTypeDistribution{{5, 90, 5}}; // Market : Limit : IOC
    std::uniform_int_distribution<int> orderQuantityDistribution{1, 10}; // Between 1 and 10 Qty of order
    std::bernoulli_distribution OrderOrCancel{0.9};

    std::unordered_map<ClientOrderId, Quantity> idStore;

    Price midPrice{};
};


#endif //RIPTIDE_NOISETRADER_H
