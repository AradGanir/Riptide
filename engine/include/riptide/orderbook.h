//
// Created by Arad Ganir on 12/26/26.
//

#ifndef RIPTIDE_ORDERBOOK_H
#define RIPTIDE_ORDERBOOK_H

#include <map>
#include "riptide/types.h"
#include "riptide/level.h"
#include "riptide/events.h"

// Price is 4 decimal points extra, so (Price)10000 = $1.000.

inline constexpr Quantity maxOrderSize = 1'000'000'000;
inline constexpr Price maxOrderPrice = 10'000'000'000; // A million dollars for a share

using SelfTradeCheck = std::function<bool(OrderId, OrderId)>;

struct BestFirst {
    Side side;
    bool operator()(const Price a, const Price b) const {
        return side == Side::Buy ? a > b : a < b;
    }
};

class OrderBook {
public:
    std::optional<OrderError> addOrder(Order& order, const SelfTradeCheck& isSameTrade = nullptr);
    std::optional<OrderError> cancelOrder(OrderId orderId);
    std::optional<OrderError> modifyOrder(OrderId orderId, Price newPrice, Quantity newQuantity, const SelfTradeCheck& isSameTrade = nullptr);

    Events takeEvents(); // Hands over every event since the last call and leaves the book's list empty

    std::optional<Price> getBestPrice(Side side) const{
        const std::map<Price, Level, BestFirst>& bookSide = side == Side::Buy ? bids : asks;
        if (bookSide.empty()) return std::nullopt;
        return bookSide.begin()->first;
    }
    Quantity quantityAt(Side side, Price price) const{
        const std::map<Price, Level, BestFirst>& bookSide = side == Side::Buy ? bids : asks;
        const auto& iterator = bookSide.find(price);
        if (iterator == bookSide.end()) return 0;
        return iterator->second.totalQuantity();
    }
    Quantity totalQuantity(Side side) const{
        const std::map<Price, Level, BestFirst>& bookSide = side == Side::Buy ? bids : asks;
        Quantity i = 0;
        for (const auto& [_, levelInfo] : bookSide) {
            i += levelInfo.totalQuantity();
        }
        return i;
    }
    std::size_t orderCount(Side side) const {
        const std::map<Price, Level, BestFirst>& bookSide = side == Side::Buy ? bids : asks;
        std::size_t count = 0;
        for (const auto& [_, level] : bookSide) {
            count += level.orderCount();
        }
        return count;
    }
    void printBook() const;

    bool orderInOrders(OrderId orderId) const { return orders.find(orderId) != orders.end();}
private:
    std::map<Price, Level, BestFirst> bids{BestFirst(Side::Buy)};
    std::map<Price, Level, BestFirst> asks{BestFirst(Side::Sell)};

    std::unordered_map<OrderId, Level::Iterator> orders;

    Events events = {};
    // Perhaps add an orderValidation?

    std::optional<OrderError> orderValidation(Price price, Quantity quantity, OrderType type);

    void matchOrders(Order& incomingOrder, const SelfTradeCheck& isSameTrade);

    void removeOrder(OrderId orderId, CancellationReason reason);
};


#endif //RIPTIDE_ORDERBOOK_H
