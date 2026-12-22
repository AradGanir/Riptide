//
// Created by Arad Ganir on 12/21/26.
//

#ifndef RIPTIDE_EVENTS_H
#define RIPTIDE_EVENTS_H

#include "types.h"

// accepted: id=x, side=Buy, Type=Type, x @ y
// filled: buy=x, sell=y, qty@price
// Reduced id=x, newQty = y
// Cancelled = id = x, qty = qty, reason=UserReason
// Updated: id = x, newQty, newPrice


struct eventCreated {
    OrderId id;
    Side side;
    OrderType type;
    Quantity quantity;
    Price price;
};

struct eventFilled {
    OrderId sellerId;
    OrderId buyerId;
    Quantity quantity;
    Price price;
};

struct eventReduced {
    OrderId id;
    Quantity newQuantity;
};

struct eventCancelled {
    OrderId id;
};

struct eventUpdated {

};





#endif //RIPTIDE_EVENTS_H
