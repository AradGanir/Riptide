//
// Created by Arad Ganir on 12/24/26.
//
#include "noise_trader.h"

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
void NoiseTrader::onEvent(const Event& event) {
    if (const auto* accepted = std::get_if<EventAccepted>(&event)) {
        idStore[accepted->id] =  accepted->quantity;
    } else if (const auto* filled = std::get_if<EventFilled>(&event)) {
        idStore[filled->buyerId] -= filled->quantity;
        if (idStore[filled->buyerId] == 0) {
            idStore.erase(filled->buyerId);
        }
        idStore[filled->sellerId] -= filled->quantity;
        if (idStore[filled->sellerId] == 0) {
            idStore.erase(filled->sellerId);
        }
    } else if (const auto* reduced = std::get_if<EventReduced>(&event)) {
        idStore[reduced->id] = reduced->newQuantity;
    } else if (const auto* cancelled = std::get_if<EventCancelled>(&event)) {
        idStore.erase(cancelled->id);
    } else if (const auto* bookUpdate = std::get_if<EventBookUpdate>(&event)) {
        return;
    } else {
        return;
    }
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
    Price bestBid = orderBook.getBestBid().value_or(100);
    Price bestAsk = orderBook.getBestAsk().value_or(100);
    Price price = (bestBid + bestAsk) / 2 + (coinFlip(rng) ? 5 : -5);
    return price;
}

Quantity NoiseTrader::randomQuantity() {
    return orderQuantityDistribution(rng);
}