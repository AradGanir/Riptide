//
// Created by Arad Ganir on 12/27/26.
//

#ifndef RIPTIDE_EXCHANGE_H
#define RIPTIDE_EXCHANGE_H

#include <map>
#include "riptide/types.h"
#include "riptide/messages.h"
#include "riptide/orderbook.h"
#include "riptide/tracker.h"

struct Owner {
    TraderNumber trader;
    ClientOrderId clientId;
};

struct OrderRequest {
    ClientOrderId clientId;
    Side side;
    OrderType orderType;
    std::optional<Price> price;
    Quantity quantity;
};

class Exchange {
public:
    void placeOrder(OrderRequest& orderRequest, TraderNumber traderNumber);
    void cancelOrder(ClientOrderId clientId, TraderNumber traderNumber);
    void modifyOrder(ClientOrderId clientId, Price newPrice, Quantity newQuantity, TraderNumber traderNumber);

    void publishEvents();
    TraderNumber registerTrader(std::vector<Message>& inbox);

    void printBook() const { book.printBook(); }
    void printMetrics() { metrics.printMetrics(); }

    void marketOpen();
    void sampleMetrics(std::uint64_t step) { metrics.sample(book, step); }

private:
    TraderNumber nextTraderNumber = 0;
    OrderId nextOrderId = 0;

    OrderBook book;
    Tracker metrics;

    std::unordered_map<TraderNumber, std::unordered_map<ClientOrderId, OrderId>> clientToOrder;
    std::unordered_map<OrderId, Owner> orderOwners;

    void pushPublicMessage(PublicMessage message);
    void pushPrivateMessage(PrivateMessage message, TraderNumber traderNumber);
    void pushTrackerMessage(Event event);
    void forgetOrders(OrderId orderId);

    std::unordered_map<TraderNumber, Inbox*> inboxes;

};
#endif //RIPTIDE_EXCHANGE_H
