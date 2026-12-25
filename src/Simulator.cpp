//
// Created by Arad Ganir on 12/24/26.
//

#include "Simulator.h"

Simulator::Simulator(const unsigned seed) : trader{seed}, rng {seed} {}
// TODO: give simulator an ID distribution. That way, every single ID creation call defers here so we dont get any miscommunication
void Simulator::runBook(long long length) {
    for (OrderId id = 1; id <= length; ++id) {
        if (OrderOrCancel(rng) || trader.emptyIdStore()) {
            Order order = trader.nextOrder(book, id);
            book.addOrder(order);
        } else {
            OrderId id = trader.cancelRandomOrder(book);
            book.cancelOrder(id);
        }
        for (const Event& event : book.getEventBuffer()) {
            trader.onEvent(event);
            //metrics.onEvent(event, id);
        }
        if (id % 100 == 0) metrics.sample(book, id);
        book.clearEventBuffer();
    }
}