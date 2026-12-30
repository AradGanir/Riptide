//
// Created by Arad Ganir on 12/28/26.
//

#include "noisetrader.h"
#include "riptide/utils.h"

void NoiseTrader::act(){
    // 90% new order, 10% cancel
    if (OrderOrCancel(actionRng) || idStore.empty()) {
        // One at a time, because C++ doesn't fix the order of calls inside an argument list
        const Side side = randomSide();
        const OrderType type = randomOrderType();
        const Price price = generateNaivePrice();
        const Quantity quantity = randomQuantity();
        placeOrder(side, type, price, quantity);
    } else {
        ClientOrderId clientId = pickRandomOrder();
        cancelOrder(clientId);
    }
}

void NoiseTrader::onPrivate(const PrivateMessage& message) {
    std::visit(overloaded{
        [this](const OrderAccepted& m) {
            idStore[m.id] = m.quantity;
        },
        [this](const OrderFilled& m) {
            idStore[m.orderId] -= m.quantity;
            if (idStore[m.orderId] == 0) {
                idStore.erase(m.orderId);
            }
        },
        [this](const OrderReduced& m) {
            idStore[m.orderId] = m.newQuantity;
            if (idStore[m.orderId] == 0) {
                idStore.erase(m.orderId);
            }
        },
        [this](const OrderReplaced& m) {
            idStore[m.orderId] = m.newQuantity;
        },
        [this](const OrderCancelled& m) {
            idStore.erase(m.orderId);
        },
        [this](const ActionRejected& m) {}
    }, message);
}
void NoiseTrader::onPublic(const PublicMessage& message) {
    std::visit(overloaded {
        [this](const PublicTrade& m) {},
        [this](const PublicLevel& m) {},
        [this](const PublicQuote& m) {
            Price bestAsk = m.bestAsk == 0 ? 1'000'000 : m.bestAsk;
            Price bestBid = m.bestBid == 0 ? 1'000'000 : m.bestBid;
            midPrice = (bestAsk+bestBid) / 2;
        }
    }, message);
}
ClientOrderId NoiseTrader::pickRandomOrder() {
    std::uniform_int_distribution<std::size_t> distribution(0, idStore.size() - 1);
    auto it = idStore.begin();
    std::advance(it, distribution(rng));
    return it->first;
}

Side NoiseTrader::randomSide() {
    return coinFlip(rng) ? Side::Buy : Side::Sell;
}

OrderType NoiseTrader::randomOrderType() {
    static constexpr std::array types{OrderType::Market, OrderType::Limit, OrderType::IOC};
    return types[orderTypeDistribution(rng)];
}
// TODO: After we recreate the output, if one is empty, then we apply the coinflip to the existing market data not the 100 mark.
Price NoiseTrader::generateNaivePrice() {
    std::uniform_int_distribution<Price> distribution(1, 5);
    Price price = midPrice + (coinFlip(rng) ? 10000 : -10000) * distribution(rng);
    return price;
}

Quantity NoiseTrader::randomQuantity() {
    return orderQuantityDistribution(rng);
}