//
// Created by Arad Ganir on 12/11/26.
//

#ifndef RIPTIDE_ORDER_BOOK_H
#define RIPTIDE_ORDER_BOOK_H


#include "types.h"
#include "event_buffer.h"
#include <map>




class OrderBook {
    struct OrderEntry {
        OrderList::iterator it;
    };
public:
    OrderResult<Trades> addOrder(Order& order);
    OrderResult<bool> cancelOrder(OrderId orderId);
    OrderResult<Trades> modifyOrder(OrderId orderId, Price price, Quantity quantity);

    const int getBookSize() const {
        return orders.size();
    }

    const std::optional<Price> getBestBid() const {
        if (bids.empty()) return std::nullopt;
        return bids.begin()->first;
    }
    const std::optional<Price> getBestAsk() const {
        if (asks.empty()) return std::nullopt;
        return asks.begin()->first;
    }

    const Quantity getQuantityAt(Side side, Price price) const;

    void printBook() const;
    void printBuffer() const;

    const Buffer& getEventBuffer() const {
        return *eventBuffer.read();
    }

    const void clearEventBuffer() {
        if (eventBuffer.read()->empty()) return;
        eventBuffer.clear();
    }

private:
    int maxOrderSize = 1'000'000'000;

    std::map<Price, LevelInfo, std::greater<>> bids;
    std::map<Price, LevelInfo, std::less<>> asks;
    std::unordered_map<OrderId, OrderEntry> orders;

    EventBuffer eventBuffer;

    bool orderExists(OrderId orderId) const {
        return orders.contains(orderId);
    }

    void removeOrder(OrderId orderId, CancellationReason cancellationReason);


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
