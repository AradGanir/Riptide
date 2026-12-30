#include "Simulator.h"

Simulator::Simulator(const unsigned seed) : trader{exchange, seed} {}

void Simulator::runBook(const TimeStep length) {
    exchange.marketOpen(); // The first message, which wakes the trader for the first time

    // Stops at length - 1, like the old loop
    for (TimeStep step = 0; step < length; step++) {
        trader.wake(); // Reads its inbox, then acts. The exchange's replies are what wake it next time
        if (step % 100 == 0) exchange.sampleMetrics(step);
    }
}
