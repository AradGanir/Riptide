//
// Created by Arad Ganir on 12/11/26.
//

#ifndef RIPTIDE_TYPES_H
#define RIPTIDE_TYPES_H
#include <cstdint>
#include <iosfwd>


using Price = std::int64_t;
using Quantity = std::uint64_t;
using OrderId = std::uint64_t;

enum class Side {
    Buy,
    Sell,
};

enum class OrderType {
    Limit, // Must fill at specified price or better but can take any time, if order not filled right away gets added to book
    Market, // Must fill immediately, fills as much as possible available in market right away
};

struct Order {
    OrderId id;
    Side side;
    OrderType orderType;
    Price price;
    Quantity initialQuantity;
    Quantity remainingQuantity;
};

struct TradeInfo {
    OrderId orderId;
    Price price;
    Quantity quantity;
};




#endif //RIPTIDE_TYPES_H
