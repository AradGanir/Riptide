#include <random>

#include "order_book.h"

#include <chrono>
#include "noise_trader.h"
#include <random>

constexpr unsigned int SEED = 42;

int main() {
    OrderBook book;
    std::mt19937 rng;
    std::bernoulli_distribution OrderOrCancel(0.9); // 90% chance to add an order, 10% chance to cancel an order
    NoiseTrader trader(SEED);

    int marketOrders = 0;
    int IOCOrders = 0;
    int limitOrders = 0;
    int marketCancelled = 0;

    int matchCount = 0;


    for (OrderId id = 1; id <= 10000; ++id) {
        if (OrderOrCancel(rng) || trader.emptyIdStore()) {
            Order order = trader.nextOrder(book, id);
            book.addOrder(order);
        } else {
            OrderId id = trader.cancelRandomOrder(book);
            book.cancelOrder(id);
        }
        for (const Event& event : book.getEventBuffer()) {
            trader.onEvent(event);
        }
        book.clearEventBuffer();
    }
    book.printBook();

}