//
// Created by Arad Ganir on 12/11/26.
//

#include "order_book.h"

Trades OrderBook::addOrder(Order& order) {
    Trades trades;
    if (orders.contains(order.id)) return {};
    // Attempt to match here


    // Suppose you couldn't match. Then, leftover order must be added to resting book
    // `orders` and it needs to be put into the price level. Also, the level needs to
    // be updated.

    // Market orders must never be recorded in resting
    if (order.orderType == OrderType::Market) {
        return trades;
    }

    // Init an iterator
    OrderList::iterator iterator;

    // Figure out which side, then get a list of all orders in price and add new
    if (order.side == Side::Buy) {
        auto& ordersAtPrice = bids[order.price];
        iterator = ordersAtPrice.insert(ordersAtPrice.end(), order);
    } else {
        auto& ordersAtPrice = asks[order.price];
        iterator = ordersAtPrice.insert(ordersAtPrice.end(), order);
    }


    // once order in price, add it to resting order list
    orders.insert({order.id, OrderEntry{iterator}});
    return trades;
}


bool OrderBook::cancelOrder(OrderId orderId) {
    // boolean output refers to if the order exists?
    if (!orderExists(orderId)) return false;
    // Need to remove order from two places.
    // One, look for the order inside the orders mapping
    // Remove from the price list
    // then erase from orders mapping

    auto [orderIterator] = orders.at(orderId);
    orders.erase(orderId);

    Price price = orderIterator->price;
    if (orderIterator->side == Side::Buy) {
        auto& ordersAtPrice = bids[price];
        ordersAtPrice.erase(orderIterator);
        if (ordersAtPrice.empty() ) bids.erase(price);

    } else {
        auto& ordersAtPrice = asks[price];
        ordersAtPrice.erase(orderIterator);
        if (ordersAtPrice.empty()) asks.erase(price);
    }
    return true;
}


