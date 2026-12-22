//
// Created by Arad Ganir on 12/21/26.
//

#ifndef RIPTIDE_EVENTS_H
#define RIPTIDE_EVENTS_H

#include <variant>
#include <optional>
#include "types.h"

// accepted: id=x, side=Buy, Type=Type, x @ y
// filled: buy=x, sell=y, qty@price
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

    auto operator<=>(const EventAccepted&) const = default;
};

struct EventFilled {
    OrderId buyerId;
    OrderId sellerId;
    Quantity quantity;
    Price price;

    auto operator<=>(const EventFilled&) const = default;
};

struct EventReduced {
    OrderId id;
    Quantity newQuantity;

    auto operator<=> (const EventReduced&) const = default;
};

struct EventCancelled {
    OrderId id;
    Quantity quantity;
    CancellationReason reason;

    auto operator<=> (const EventCancelled&) const = default;
};

struct EventBookUpdate {
    Side side;
    Price price;
    Quantity newTotal;

    auto operator<=> (const EventBookUpdate&) const = default;
};

using Event = std::variant<EventAccepted, EventFilled, EventReduced, EventCancelled, EventBookUpdate>;
using Buffer = std::vector<Event>;


#endif //RIPTIDE_EVENTS_H
