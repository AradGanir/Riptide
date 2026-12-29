//
// Created by Arad Ganir on 12/24/26.
//
#include "noise_trader.h"
#include "../engine/include/riptide/utils.h"
#include <array>

NoiseTrader::NoiseTrader(const unsigned seed) { rng.seed(seed); }

Order NoiseTrader::nextOrder(const OrderBook& orderBook, OrderId orderId) {
    Order order = Order{
        orderId, // Order ID
        randomSide(), // SIDE
        randomOrderType(), // Type
        generateNaivePrice(orderBook),// Price
        randomQuantity(),// Quantity
    };
    return order;
}

OrderId NoiseTrader::cancelRandomOrder(const OrderBook& orderBook) {
    std::uniform_int_distribution<std::size_t> distribution(0, idStore.size() - 1);
    auto it = idStore.begin();
    std::advance(it, distribution(rng));
    return it->first;
}

// TODO: only works for one trader. When we add a second trader, will add EVERY accepted order into its own ownership. Addtly, will create orders when they dont exist.
void NoiseTrader::onEvent(const Event& event, const TimeStep step) {
    std::visit(overloaded{
        [this](const EventAccepted &accepted) { idStore[accepted.id] =  accepted.quantity; },
        [this](const EventFilled &filled) {
            idStore[filled.buyerId] -= filled.quantity;
            if (idStore[filled.buyerId] == 0) {
                idStore.erase(filled.buyerId);
            }
            idStore[filled.sellerId] -= filled.quantity;
            if (idStore[filled.sellerId] == 0) {
                idStore.erase(filled.sellerId);
            }
        },
        [this](const EventReduced reduced) { idStore[reduced.id] = reduced.newQuantity; },
        [this](const EventCancelled &cancelled) { idStore.erase(cancelled.id); },
        [this](const EventBookUpdate &bookUpdate) { /* Handle book update event */ }
    }, event);
}

// ------------------- HELPERS --------------------------
Side NoiseTrader::randomSide() {
    return coinFlip(rng) ? Side::Buy : Side::Sell;
}

OrderType NoiseTrader::randomOrderType() {
    static constexpr std::array types{OrderType::Market, OrderType::Limit, OrderType::IOC};
    return types[orderTypeDistribution(rng)];
}

Price NoiseTrader::generateNaivePrice(const OrderBook& orderBook) {
    Price bestBid = orderBook.getBestPrice(Side::Buy).value_or(100);
    Price bestAsk = orderBook.getBestPrice(Side::Sell).value_or(100);
    Price price = (bestBid + bestAsk) / 2 + (coinFlip(rng) ? 5 : -5);
    return price;
}

Quantity NoiseTrader::randomQuantity() {
    return orderQuantityDistribution(rng);
}