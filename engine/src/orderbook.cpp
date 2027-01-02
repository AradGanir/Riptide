//
// Created by Arad Ganir on 12/26/26.
//

#include "riptide/orderbook.h"

#include "riptide/types.h"

#include <utility>
#include <format>
#include <iostream>
#include <ranges>

std::optional<OrderError> OrderBook::orderValidation(Price price, Quantity quantity, OrderType type) {
    if (quantity <= 0 || quantity > maxOrderSize) return OrderError::QuantityInvalid;
    // Market orders take any price, so theirs is ignored
    if (type != OrderType::Market && (price <= 0 || price > maxOrderPrice)) return OrderError::PriceInvalid;
    return std::nullopt;
}

std::optional<OrderError> OrderBook::addOrder(Order &order, const SelfTradeCheck& isSameTrader) {
    // Validation Steps
    if (orders.contains(order.id)) return OrderError::DuplicateId;
    if (order.initialQuantity != order.remainingQuantity) return OrderError::QuantityInvalid;
    if (auto error = orderValidation(order.price, order.initialQuantity, order.type); error.has_value()) return error;

    // Market orders have no price, so the one passed in is not reported
    std::optional<Price> eventPrice = order.type == OrderType::Market ? std::nullopt : std::optional(order.price);
    events.push_back(EventAccepted{order.id, order.side, order.type, order.initialQuantity, eventPrice});

    matchOrders(order, isSameTrader);
    if (order.remainingQuantity == 0) return std::nullopt;

    if (order.type==OrderType::Market || order.type==OrderType::IOC) {
        events.push_back(EventCancelled{order.id, order.remainingQuantity, CancellationReason::LeftoverOrder});
        return std::nullopt;
    }

    // Grab our trusty side.
    std::map<Price, Level, BestFirst>& bookSide = order.side == Side::Buy ? bids : asks;
    auto orderIterator = bookSide[order.price].add(order);
    events.push_back(EventBookUpdate{order.side, order.price, bookSide[order.price].totalQuantity()});
    orders.insert({order.id, orderIterator});
    return std::nullopt;
}

void OrderBook::removeOrder(OrderId orderId, CancellationReason cancellationReason) {
    Level::Iterator& levelIterator = orders.at(orderId);
    events.push_back(EventCancelled{orderId, levelIterator->remainingQuantity, cancellationReason});

    Side side = levelIterator->side;
    Price levelPrice = levelIterator->price;
    std::map<Price, Level, BestFirst>& bookSide = side == Side::Buy ? bids : asks;
    Level& level = bookSide.at(levelPrice);

    level.remove(levelIterator); // type : Level
    // After the remove, so the total no longer counts this order. The order is gone, so use the copies.
    events.push_back(EventBookUpdate{side, levelPrice, level.totalQuantity()});

    if (level.empty()) {
        bookSide.erase(levelPrice);
    }
    orders.erase(orderId);

}
std::optional<OrderError> OrderBook::cancelOrder(OrderId orderId) { // verbose for simplicity's sake fuck having two sides with DIFFERENT TYPES
    if (!orders.contains(orderId)) return OrderError::IdNotFound;
    removeOrder(orderId, CancellationReason::UserCancelled);
    return std::nullopt;
}

std::optional<OrderError> OrderBook::modifyOrder(OrderId orderId, Price newPrice, Quantity newQuantity, const SelfTradeCheck& isSameTrader) {
    if (!orders.contains(orderId)) return OrderError::IdNotFound;
    if (auto error = orderValidation(newPrice, newQuantity, OrderType::Limit); error.has_value()) return error;

    Level::Iterator& order = orders.at(orderId);
    std::map<Price, Level, BestFirst>& bookSide = order->side == Side::Buy ? bids : asks;
    Price levelPrice = order->price;
    Level& level = bookSide.at(levelPrice);

    if (newPrice == order->price && newQuantity <= order->remainingQuantity) {
        Quantity reducedBy = order->remainingQuantity - newQuantity;
        level.reduce(order, reducedBy);

        events.push_back(EventReduced {orderId, newQuantity});
        events.push_back(EventBookUpdate{order->side, order->price, level.totalQuantity()});
        return std::nullopt;
    }
    Order replacement{orderId, order->side, order->type, newPrice, newQuantity, newQuantity};
    removeOrder(orderId, CancellationReason::OrderModification);
    return addOrder(replacement, isSameTrader);

}

void OrderBook::matchOrders(Order &incomingOrder, const SelfTradeCheck& isSameTrader) {
    // Add Verifications LATER

    std::map<Price, Level, BestFirst>& bookSide = incomingOrder.side == Side::Buy ? asks : bids;
    while (true) {
        if (bookSide.empty()) break;
        auto& [bookPrice, bookLevel] = *bookSide.begin();

        if (!(incomingOrder.type == OrderType::Market)) {
            if ((incomingOrder.price < bookPrice && incomingOrder.side==Side::Buy)
                 || (incomingOrder.price > bookPrice && incomingOrder.side==Side::Sell)
            ) break;
        }

        while (incomingOrder.remainingQuantity > 0 && !bookLevel.empty()) {
            auto& order = bookLevel.front();

            const bool buying = incomingOrder.side == Side::Buy;
            if (isSameTrader && isSameTrader(incomingOrder.id, order.id)) {
                const OrderId restingId = order.id;
                const Quantity restingQty = order.remainingQuantity;

                orders.erase(restingId);
                bookLevel.fillFront(restingQty);

                events.push_back(EventCancelled{restingId, restingQty, CancellationReason::SelfTrade});
                events.push_back(EventBookUpdate{buying ? Side::Sell : Side::Buy, bookPrice, bookLevel.totalQuantity()});
                continue;
            }

            const Quantity qty = std::min(incomingOrder.remainingQuantity, order.remainingQuantity);

            // Before fillFront, which destroys the resting order if it is fully filled
            const OrderId buyerId = buying ? incomingOrder.id : order.id;
            const OrderId sellerId = buying ? order.id : incomingOrder.id;
            events.push_back(EventFilled{incomingOrder.side, buyerId, sellerId, qty, bookPrice});

            if (qty == order.remainingQuantity) orders.erase(order.id);
            incomingOrder.Fill(qty);
            bookLevel.fillFront(qty);

            // After fillFront, so the total is the new one
            events.push_back(EventBookUpdate{buying ? Side::Sell : Side::Buy, bookPrice, bookLevel.totalQuantity()});
        }

        if (bookLevel.empty()) bookSide.erase(bookPrice);
        if (incomingOrder.remainingQuantity == 0) break;
    }
}

void OrderBook::printBook() const {
    const auto printRow = [](const auto& price, const auto& quantity, const auto& orderCount) {
        std::cout << std::format("{:>8} | {:>8} | {:>8}\n", price, quantity, orderCount);
    };

    printRow("Price", "Qty", "ORDERS");

    std::cout << "------------ ASKS ------------\n";
    for (const auto& [price, level] : asks | std::views::reverse) {
        printRow(price, level.totalQuantity(), level.orderCount());
    }

    const auto bestBid = getBestPrice(Side::Buy);
    const auto bestAsk = getBestPrice(Side::Sell);

    std::string label = " spread: n/a ";
    if (bestBid && bestAsk) label = std::format(" spread: {} ", *bestAsk - *bestBid);
    std::cout << std::format("{:-^30}\n", label);

    for (const auto& [price, level] : bids) {
        printRow(price, level.totalQuantity(), level.orderCount());
    }
    std::cout << "------------ BIDS ------------\n";
}

Events OrderBook::takeEvents() {
    return std::exchange(events, {});
}
