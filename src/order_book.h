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

    const std::optional<Buffer> getEventBuffer() const {
        if (eventBuffer.read()->empty()) return std::nullopt;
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

    OrderResult<bool> validateOrder(const OrderId orderId, const Price price, const Quantity quantity) {
        if (!orderExists(orderId)) return {false, OrderError::IdNotFound};
        if (price <= 0) return {false, OrderError::PriceNonPositive};
        if (quantity == 0) return {false, OrderError::QuantityNonPositive};
        if (quantity > maxOrderSize) return {false, OrderError::QuantityTooLarge};

        return {true, std::nullopt};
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
