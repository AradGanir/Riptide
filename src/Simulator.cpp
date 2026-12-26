//
// Created by Arad Ganir on 12/24/26.
//

#include "Simulator.h"

Simulator::Simulator(const unsigned seed) : trader{seed}, rng {seed} {}
// TODO: give simulator an ID distribution. That way, every single ID creation call defers here so we dont get any miscommunication
void Simulator::runBook(const TimeStep length) {
    for (uint64_t timeStep = 1; timeStep < length; timeStep++) {
        if (OrderOrCancel(rng) || trader.emptyIdStore()) {
            Order order = trader.nextOrder(book, id);
            id++;
            book.addOrder(order);
        } else {
            OrderId cancelId = trader.cancelRandomOrder(book);
            book.cancelOrder(cancelId);
        }

        for (const Event& event : book.getEventBuffer()) {
            trader.onEvent(event, timeStep);
            metrics.onEvent(event, timeStep);
        }
        book.clearEventBuffer();
        if (timeStep % 100 == 0) metrics.sample(book, timeStep);
        if (timeStep % (1'000'000) == 0) std::cout << "Simulated " << timeStep << " steps." << std::endl;
    }
}