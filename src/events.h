//
// Created by Arad Ganir on 12/21/26.
//

#ifndef RIPTIDE_EVENTS_H
#define RIPTIDE_EVENTS_H

#include <iostream>
#include <variant>
#include <string>
#include <optional>
#include "types.h"

// accepted: id=x, side=Buy, Type=Type, x @ y
// filled: aggressor=side, buy=x, sell=y, qty@price
// Reduced id=x, newQty = y
// Cancelled = id = x, qty = qty, reason=UserReason
// BookUpdate: side, price, new quantity!

struct EventAccepted {
    // Negative prices are not allowed. When printing to event stream, we set price=MKT by keeping the price null.
    OrderId id;
    Side side;
    OrderType type;
    Quantity quantity;
    std::optional<Price> price;
    // accepted: id=x, side, order, q @ price / 0
    auto operator<=>(const EventAccepted&) const = default;

    friend auto& operator<<(std::ostream& os, const EventAccepted& e) {
        return os << "accepted: "
                  << "id=" << e.id << ", "
                  << (e.side == Side::Buy ? "buy": "sell") << ", "
                  << to_string(e.type) << ", "
                  << e.quantity << "@" << (e.price ? std::to_string(e.price.value()) : "MKT") << ".";
    }
};

struct EventFilled {
    Side aggressor; // Side of the incoming order. Its ID is buyerId for a buy, sellerId for a sell
    OrderId buyerId;
    OrderId sellerId;
    Quantity quantity;
    Price price;

    auto operator<=>(const EventFilled&) const = default;

    friend auto& operator<<(std::ostream& os, const EventFilled& e) {
        return os << "filled: "
                    << "aggressor=" << (e.aggressor == Side::Buy ? "buy" : "sell") << ", "
                    << "buyId= " << e.buyerId << ", "
                    << "sellerId= " << e.sellerId << ", "
                    << e.quantity << "@" << e.price << ".";
    }
};

struct EventReduced {
    OrderId id;
    Quantity newQuantity;

    auto operator<=> (const EventReduced&) const = default;

    friend auto& operator<<(std::ostream& os, const EventReduced& e) {
        return os << "reduced: "
        << "id= " << e.id << ", "
        << "newQuantity= " << e.newQuantity << ".";
    }
};

struct EventCancelled {
    OrderId id;
    Quantity quantity;
    CancellationReason reason;

    auto operator<=> (const EventCancelled&) const = default;

    friend auto& operator<<(std::ostream& os, const EventCancelled& e) {
        return os << "cancelled: "
        << "id=" << e.id << ", "
        << "quantity=" << e.quantity << "."
        << "Reason: " << to_string(e.reason) << ".";
    }
};

struct EventBookUpdate {
    Side side;
    Price price;
    Quantity newTotal;

    auto operator<=> (const EventBookUpdate&) const = default;
    // book update  side=buy price=90 qty=5
    friend auto& operator<<(std::ostream& os, const EventBookUpdate& e) {
        return os << "book update: "
        << "side=" << (e.side == Side::Buy ? "buy": "sell") << ", "
        << "price=" << e.price << ", "
        << "qty=" << e.newTotal;
    }
};

using Event = std::variant<EventAccepted, EventFilled, EventReduced, EventCancelled, EventBookUpdate>;
using Buffer = std::vector<Event>;


#endif //RIPTIDE_EVENTS_H
