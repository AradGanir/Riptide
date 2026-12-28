//
// Created by Arad Ganir on 12/26/26.
//

#include "riptide/orderbook.h"

#include "riptide/types.h"

std::optional<OrderError> OrderBook::orderValidation(Price price, Quantity quantity, OrderType type) {
    if (quantity <= 0 || quantity > maxOrderSize) return OrderError::QuantityInvalid;
    // Market orders take any price, so theirs is ignored
    if (type != OrderType::Market && (price <= 0 || price > maxOrderPrice)) return OrderError::PriceInvalid;
    return std::nullopt;
}

std::optional<OrderError> OrderBook::addOrder(Order &order) {
    // Validation Steps
    if (orders.contains(order.id)) return OrderError::DuplicateId;
    if (auto error = orderValidation(order.price, order.initialQuantity, order.type); error.has_value()) return error;

    matchOrders(order);
    if (order.remainingQuantity == 0) return std::nullopt;

    if (order.type==OrderType::Market || order.type==OrderType::IOC) {
        return std::nullopt;
    }

    // Grab our trusty side.
    std::map<Price, Level, BestFirst>& bookSide = order.side == Side::Buy ? bids : asks;
    auto orderIterator = bookSide[order.price].add(order);
    orders.insert({order.id, orderIterator});
    return std::nullopt;
}

void OrderBook::removeOrder(OrderId orderId, CancellationReason cancellationReason) {
    Level::Iterator& levelIterator = orders.at(orderId);

    std::map<Price, Level, BestFirst>& bookSide = levelIterator->side == Side::Buy ? bids : asks;
    Price levelPrice = levelIterator->price;
    Level& level = bookSide.at(levelPrice);

    level.remove(levelIterator); // type : Level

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

std::optional<OrderError> OrderBook::modifyOrder(OrderId orderId, Price newPrice, Quantity newQuantity) {
    if (!orders.contains(orderId)) return OrderError::IdNotFound;
    if (auto error = orderValidation(newPrice, newQuantity, OrderType::Limit); error.has_value()) return error;

    Level::Iterator& order = orders.at(orderId);
    std::map<Price, Level, BestFirst>& bookSide = order->side == Side::Buy ? bids : asks;
    Price levelPrice = order->price;
    Level& level = bookSide.at(levelPrice);

    if (newPrice == order->price && newQuantity <= order->remainingQuantity) {
        Quantity reducedBy = order->remainingQuantity - newQuantity;
        level.reduce(order, reducedBy);

        // EVENT STUFF
        return std::nullopt;
    }
    Order replacement{orderId, order->side, order->type, newPrice, newQuantity, newQuantity};
    removeOrder(orderId, CancellationReason::OrderModification);
    return addOrder(replacement);

}

bool OrderBook::canMatch(Side side, Price price) const {
    if (side==Side::Buy) {
        if (asks.empty()) return false;
        const Price bestAsk = asks.begin()->first;
        return price >= bestAsk;
    }
    if (bids.empty()) return false;
    const Price bestBid = bids.begin()->first;
    return price <= bestBid;
}

void OrderBook::matchOrders(Order &incomingOrder) {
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
            const Quantity qty = std::min(incomingOrder.remainingQuantity, order.remainingQuantity);
            if (qty == order.remainingQuantity) orders.erase(order.id);
            incomingOrder.Fill(qty);
            bookLevel.fillFront(qty);

            // Here we would include the events code in a few minutes
        }

        if (bookLevel.empty()) bookSide.erase(bookPrice);
        if (incomingOrder.remainingQuantity == 0) break;
    }
}

