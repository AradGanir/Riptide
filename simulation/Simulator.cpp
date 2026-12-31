#include "Simulator.h"

Simulator::Simulator(const unsigned seed) : trader{exchange, seed} {}

void Simulator::runBook(const TimeStep length) {
    exchange.marketOpen(); // The first message, which wakes the trader for the first time
    trader.wake(); // Puts the first request in the queue

    for (TimeStep step = 0; step < length; step++) {
        if (!exchange.processNextAction()) break; // An empty queue means no new messages, so nobody would wake again
        if (step % 100 == 0) exchange.sampleMetrics(step);
        trader.wake(); // Reads its inbox, then adds its next request to the queue
    }
}
