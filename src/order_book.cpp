//
// Created by Arad Ganir on 12/11/26.
//

#include "order_book.h"
#include <optional>
#include <iostream>
#include <ranges>


OrderResult<Trades> OrderBook::addOrder(Order& order) {
    Trades trades;
    // If the order ID already exists, return an error
    if (orders.contains(order.id)) return {trades,OrderError::DuplicateId}; // How can i differentiate between reject + cancel?
    if (order.initialQuantity != order.remainingQuantity) return {trades, OrderError::IncompleteArrival};
    if (order.initialQuantity <= 0) return {trades, OrderError::QuantityNonPositive};
    if (order.initialQuantity > maxOrderSize) return {trades, OrderError::QuantityTooLarge};
    if (order.price <= 0 && !(order.orderType == OrderType::Market)) return {trades, OrderError::PriceNonPositive};

    // Attempt to match here
    std::optional<Price> streamPrice = (order.orderType == OrderType::Market) ? std::nullopt : std::optional(order.price);

    eventBuffer.append(EventAccepted{order.id, order.side, order.orderType, order.initialQuantity, streamPrice});

    trades = matchOrders(order); // ALREADY ADDS BUFFERS
    if (order.remainingQuantity == 0) return {trades, std::nullopt}; // DONT NEED TO SEND BOOK UPDATES HERE?


    // Suppose you couldn't match. Then, leftover order must be added to resting book
    // `orders` and it needs to be put into the price level. Also, the level needs to
    // be updated.

    // Market orders must never be recorded in resting
    if (order.orderType == OrderType::Market || order.orderType == OrderType::IOC) {
        eventBuffer.append(EventCancelled{order.id,  order.remainingQuantity, CancellationReason::LeftoverOrder}); // Get rid of resting order
        return {trades, std::nullopt}; // Don't need to send a book update?
    }

    // Init an iterator
    OrderList::iterator iterator;

    // Figure out which side, then get a list of all orders in price and add new
    if (order.side == Side::Buy) {
        auto& ordersAtPrice = bids[order.price].orderList;
        iterator = ordersAtPrice.insert(ordersAtPrice.end(), order);
        bids[order.price].quantity += order.remainingQuantity;
        eventBuffer.append(EventBookUpdate({Side::Buy, order.price, bids[order.price].quantity}));
    } else {
        auto& ordersAtPrice = asks[order.price].orderList;
        iterator = ordersAtPrice.insert(ordersAtPrice.end(), order);
        asks[order.price].quantity += order.remainingQuantity;
        eventBuffer.append(EventBookUpdate({Side::Sell, order.price, asks[order.price].quantity}));
    }


    // once order in price, add it to resting order list
    orders.insert({order.id, OrderEntry{iterator}});
    return {trades, std::nullopt};
}

void OrderBook::removeOrder(OrderId orderId, CancellationReason cancellationReason) {
    auto [orderIterator] = orders.at(orderId);
    eventBuffer.append(EventCancelled{orderId, orderIterator->remainingQuantity, cancellationReason});

    orders.erase(orderId);

    Price price = orderIterator->price;
    if (orderIterator->side == Side::Buy) {
        auto& ordersAtPrice = bids[price].orderList;
        Quantity newQuantity = bids[price].quantity - orderIterator->remainingQuantity;
        bids[price].quantity = newQuantity;
        eventBuffer.append(EventBookUpdate{Side::Buy, price, newQuantity});

        ordersAtPrice.erase(orderIterator);
        if (ordersAtPrice.empty() ) bids.erase(price);

    } else {
        auto& ordersAtPrice = asks[price].orderList;
        Quantity newQuantity = asks[price].quantity - orderIterator->remainingQuantity;
        asks[price].quantity = newQuantity;
        eventBuffer.append(EventBookUpdate{Side::Sell, price, newQuantity});
        ordersAtPrice.erase(orderIterator);
        if (ordersAtPrice.empty()) asks.erase(price);
    }
}


OrderResult<bool> OrderBook::cancelOrder(const OrderId orderId) {
    // boolean output refers to if the order exists?
    if (!orderExists(orderId)) return {false, OrderError::IdNotFound};
    // Need to remove order from two places.
    // One, look for the order inside the orders mapping
    // Remove from the price list
    // then erase from orders mapping
    removeOrder(orderId, CancellationReason::UserCancelled);
    return {true, std::nullopt};
}

OrderResult<Trades> OrderBook::modifyOrder(const OrderId orderId, const Price newPrice, const Quantity newQuantity) {
    if (!orderExists(orderId)) return {{}, OrderError::IdNotFound};
    if (newPrice <= 0) return {{}, OrderError::PriceNonPositive};
    if (newQuantity == 0) return {{}, OrderError::QuantityNonPositive};
    if (newQuantity > maxOrderSize) return {{}, OrderError::QuantityTooLarge};

    Order& order = *orders.at(orderId).it;

    if (newPrice == order.price && newQuantity <= order.remainingQuantity) {
        const Quantity reduction = order.remainingQuantity - newQuantity;
        order.initialQuantity -= reduction;
        order.remainingQuantity -= reduction;

        LevelInfo& level = order.side == Side::Buy ? bids.at(order.price) : asks.at(order.price);
        level.quantity -= reduction;

        eventBuffer.append(EventReduced {orderId, newQuantity});
        eventBuffer.append(EventBookUpdate{order.side, order.price, level.quantity});

        return {{} ,std::nullopt};
    }
    Order replacement{orderId, order.side, order.orderType, newPrice, newQuantity, newQuantity};
    removeOrder(orderId, CancellationReason::OrderModification);
    return addOrder(replacement);
}

Trades OrderBook::matchOrders(Order& incoming) {
    Trades trades;
    trades.reserve(orders.size()); // To make sure memory safe?

    if (incoming.side == Side::Buy) {
        while (true) {
            if (asks.empty()) break;
            auto& [askPrice, asksLevel] = *asks.begin();
            auto& asksList = asksLevel.orderList;
            if (incoming.orderType == OrderType::Limit || incoming.orderType == OrderType::IOC) {
                if (incoming.price < askPrice) break;
            }


            while (incoming.remainingQuantity > 0 && !asksList.empty()) {
                auto& ask = asksList.front();
                Quantity qty = std::min(incoming.remainingQuantity, ask.remainingQuantity);

                incoming.Fill(qty);
                ask.Fill(qty);

                Trade trade = {
                    TradeInfo{ incoming.id, ask.price, qty},
                    TradeInfo{ask.id, ask.price, qty},
                };
                asksLevel.quantity -= qty;
                Quantity newQuantity = asks[ask.price].quantity;

                eventBuffer.append(EventFilled{incoming.side, incoming.id, ask.id, qty, ask.price});

                if (ask.remainingQuantity == 0) {
                    orders.erase(ask.id);
                    asksList.pop_front();
                }
                trades.push_back(trade);
                eventBuffer.append(EventBookUpdate{Side::Sell, askPrice, newQuantity});
            }

            if (asksList.empty()) asks.erase(askPrice);
            if (incoming.remainingQuantity == 0) {
                break;
            }
        }
    } else {
        while (true) {
            if (bids.empty()) break;
            auto& [bidPrice, bidsLevel] = *bids.begin();
            auto& bidsList = bidsLevel.orderList;
            if (incoming.orderType == OrderType::Limit || incoming.orderType == OrderType::IOC) {
                if (incoming.price > bidPrice) break;
            }


            while (incoming.remainingQuantity > 0 && !bidsList.empty()) {
                auto& bid = bidsList.front();
                Quantity qty = std::min(incoming.remainingQuantity, bid.remainingQuantity);
                incoming.Fill(qty);
                bid.Fill(qty);

                Trade trade = {
                    TradeInfo{ bid.id, bid.price, qty},
                    TradeInfo{incoming.id, bid.price, qty},
                };

                eventBuffer.append(EventFilled{incoming.side, bid.id, incoming.id, qty, bid.price});

                bidsLevel.quantity -= qty;
                Quantity newQuantity = bids[bid.price].quantity;
                if (bid.remainingQuantity == 0) {
                    orders.erase(bid.id);
                    bidsList.pop_front();
                }
                trades.push_back(trade);
                eventBuffer.append(EventBookUpdate{Side::Buy, bidPrice, newQuantity});
            }
            if (bidsList.empty()) bids.erase(bidPrice);
            if (incoming.remainingQuantity == 0) break;
        }
    }
    return trades;
}


std::string getCell(const std::string &str) {
    const int cellLength = 8;
    const int wLen = str.length();

    std::string spaces(cellLength - wLen, ' ');
    return spaces + str;
}

Quantity OrderBook::getQuantityAt(Side side, Price price) const{
    if (side == Side::Buy) {
        if (auto it = bids.find(price); it != bids.end()) {
            return it->second.quantity;
        }
    }
    if (side == Side::Sell) {
        if (auto it = asks.find(price); it != asks.end()) {
            return it->second.quantity;
        }
    }
    return 0;
}



void OrderBook::printBook() const{
    // std::to_string(x)
    std::cout << getCell("Price") << " | " << getCell("Qty") << " | " << getCell("ORDERS") << std::endl;
    std::cout << "------------ ASKS ------------" << std::endl;
    for (const auto& [askPrice, askInfo] : asks | std::views::reverse) {
        std::cout << getCell(std::to_string(askPrice)) << " | " << getCell(std::to_string(askInfo.quantity)) << " | " << getCell(std::to_string(askInfo.orderList.size())) << std::endl;
    }

    const auto bestBid = getBestBid();
    const auto bestAsk = getBestAsk();

    std::string label = " spread: n/a";
    if (getBestBid() && getBestAsk()) label = std::format(" spread: {} ", *bestAsk-*bestBid);
    std::cout << std::format("{:-^30}", label) << std::endl;

    for (const auto& [bidPrice, bidInfo] : bids) {
        std::cout << getCell(std::to_string(bidPrice)) << " | " << getCell(std::to_string(bidInfo.quantity)) << " | " << getCell(std::to_string(bidInfo.orderList.size())) << std::endl;
    }
    std::cout << "------------ BIDS ------------" << std::endl;
}

void OrderBook::printBuffer() const{
    for (const auto& event : getEventBuffer()) {
        std::visit ([&](const auto& e) {
            std::cout << e << std::endl;
        }, event);
    }
}

