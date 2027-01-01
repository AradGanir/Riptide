#ifndef RIPTIDE_SIMULATOR_H
#define RIPTIDE_SIMULATOR_H

#include "riptide/exchange.h"
#include "traders/noisetrader.h"

class Simulator {
public:
    explicit Simulator(unsigned seed);
    void runBook(TimeStep length);

    void printBook() const { exchange.printBook(); }
    void printMetrics() { exchange.printMetrics(); }

    void setSettings(const Settings& settings) { exchange.setSettings(settings); }

private:
    Exchange exchange; // Before trader, because the trader registers with it
    NoiseTrader trader;
};

#endif //RIPTIDE_SIMULATOR_H
