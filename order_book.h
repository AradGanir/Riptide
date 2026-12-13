//
// Created by Arad Ganir on 12/11/26.
//

#ifndef RIPTIDE_ORDER_BOOK_H
#define RIPTIDE_ORDER_BOOK_H

#include "types.h"
#include <map>


template<typename T>
struct Result {
    T value;
    bool ok;
};

class OrderBook {
    struct OrderEntry {
        OrderList::iterator it;
    };
public:
    Result<Trades> addOrder(Order& order);
    bool cancelOrder(OrderId orderId);

    const std::optional<Price> getBestBid() const {
        if (bids.empty()) return std::nullopt;
        return bids.begin()->first;
    }
    const std::optional<Price> getBestAsk() const {
        if (asks.empty()) return std::nullopt;
        return asks.begin()->first;
    }

    void printBook() const;

private:
    std::map<Price, OrderList, std::greater<>> bids;
    std::map<Price, OrderList, std::less<>> asks;
    std::unordered_map<OrderId, OrderEntry> orders;

    bool orderExists(OrderId orderId) const {
        return orders.contains(orderId);
    }

    bool canMatch(Side side, Price price) const {
        if (side == Side::Buy) {
           if (asks.empty()) return false;
            const auto& bestAsk = getBestAsk();
            return price >= bestAsk;
        } else {
           if (bids.empty()) return false;
            const auto& bestBid = getBestBid();
            return price <= bestBid;
        }
    }

    Trades matchOrders(Order& incoming);


};


#endif //RIPTIDE_ORDER_BOOK_H
