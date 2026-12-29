//
// Created by Arad Ganir on 12/26/26.
//

#ifndef RIPTIDE_MESSAGES_H
#define RIPTIDE_MESSAGES_H

#include "riptide/types.h"
#include <optional>
#include <variant>

using ClientOrderId = std::uint64_t;
using TraderNumber = std::uint64_t; // TODO: move when defining what a trader IS.


enum class ActionType {
    New,
    Cancel,
    Modify,
};

enum class Liquidity { Maker, Taker }; // Maker means order was resting, taker means order was incoming

// ----------- Public Messages ----------------
struct PublicTrade {
    Side aggressor;
    Price price;
    Quantity quantity;
};

struct PublicLevel {
    Side side; // Which side of the book has been updated
    Price price; // Which price level
    Quantity newTotal; // Everything resting on level. 0 means level empty
};

struct PublicQuote {
    Price bestBid;
    Price bestAsk;
};
using PublicMessage = std::variant<PublicTrade, PublicLevel, PublicQuote>;
// ------------ Private Messages ----------------
// Sent only to the owner/s of a trade

struct OrderAccepted {
    ClientOrderId id;
    Side side;
    OrderType type;
    Quantity quantity;
    std::optional<Price> price;
};

struct OrderFilled {
    ClientOrderId orderId;
    Side side;
    Price price;
    Quantity quantity;
    Liquidity liquidity;
};

struct OrderReduced {
    ClientOrderId orderId;
    Quantity newQuantity;
};

struct OrderReplaced {
    ClientOrderId orderId;
    std::optional<Price> newPrice;
    Quantity newQuantity;
};

struct OrderCancelled {
    ClientOrderId orderId;
    Quantity quantity;
    CancellationReason reason;
};

struct ActionRejected {
    ActionType actionType;
    ClientOrderId orderId;
    OrderError reason;
};

using PrivateMessage = std::variant<OrderAccepted, OrderFilled, OrderReduced, OrderReplaced, OrderCancelled, ActionRejected>;

// ------------ Private Exchange Only Actions -------------
struct OrderAssigned {
    OrderId orderId;
    TraderNumber traderNumber;
    ClientOrderId clientOrderId;
};

struct RejectedAction {
    TraderNumber traderNumber;
    ActionType actionType;
    ClientOrderId orderId;
    OrderError reason;
};

using ExchangeEvent = std::variant<OrderAssigned, RejectedAction>;
using Message = std::variant<PrivateMessage, PublicMessage>;
using Inbox = std::vector<Message>;

#endif //RIPTIDE_MESSAGES_H
