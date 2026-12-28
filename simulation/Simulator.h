//
// Created by Arad Ganir on 12/24/26.
//

#ifndef RIPTIDE_SIMULATOR_H
#define RIPTIDE_SIMULATOR_H
// Own entire simulation!
// Must hold several traders, hand out orderIds
// Recording and tracking <- implement first IMO. I would like to get this done now.
#include <random>
#include "noise_trader.h"
#include "tracker.h"

// First implementation: single trader.
class Simulator {
public:
    Simulator(unsigned int);
    void runBook(const TimeStep length);
    void printBook() const { book.printBook(); }
    void printMetrics() { metrics.printMetrics(); }
private:
    OrderId id = 0;
    NoiseTrader trader; // when we have multiple traders, manage traders with vector/list? TODO: NOT SURE YET
    OrderBook book;
    Tracker metrics;

    std::mt19937 rng;
    std::bernoulli_distribution OrderOrCancel{0.9};
};


#endif //RIPTIDE_SIMULATOR_H
