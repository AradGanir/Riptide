//
// Created by Arad Ganir on 12/23/26.
//

#ifndef RIPTIDE_NOISE_TRADER_H
#define RIPTIDE_NOISE_TRADER_H
#include <random>

class NoiseTrader {
// Sends random buys and sells
public:
    NoiseTrader(const int seed): rng(seed) {};
    void nextOrder {
    }
private:
    std::mt19937 rng;
};

#endif //RIPTIDE_NOISE_TRADER_H
