//
// Created by Arad Ganir on 12/11/26.
//

#ifndef RIPTIDE_ORDER_BOOK_H
#define RIPTIDE_ORDER_BOOK_H

#include "types.h"
#include <map>

class OrderBook {
private:
    std::map<Price, OrderList, std::greater<>> bids;
    std::map<Price, OrderList, std::less<>> asks;

    struct OrderEntry {
        OrderList::iterator it;
    };
    std::unordered_map<OrderId, OrderEntry> orders;
public:
    Trades addOrder(Order order);
    bool cancelOrder(OrderId orderId);

    std::optional<Order> getBestBid();
    std::optional<Order> getBestAsk();

    void printBook();


};


#endif //RIPTIDE_ORDER_BOOK_H
