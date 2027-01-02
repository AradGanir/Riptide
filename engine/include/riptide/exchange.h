//
// Created by Arad Ganir on 12/27/26.
//

#ifndef RIPTIDE_EXCHANGE_H
#define RIPTIDE_EXCHANGE_H

#include <map>
#include <queue>
#include "riptide/types.h"
#include "riptide/messages.h"
#include "riptide/orderbook.h"
#include "riptide/tracker.h"
#include "riptide/requests.h"

struct Owner {
    TraderNumber trader;
    ClientOrderId clientId;
};

struct Settings {
    bool SelfTradingAllowed = false;
};


class Exchange {
public:
    void requestPlaceOrder(OrderRequest& orderRequest, TraderNumber traderNumber);
    void requestCancelOrder(ClientOrderId clientId, TraderNumber traderNumber);
    void requestModifyOrder(ClientOrderId clientId, Price newPrice, Quantity newQuantity, TraderNumber traderNumber);

    bool processNextAction(); // Runs the oldest request in the queue. Returns false if there was none

    void publishEvents();
    TraderNumber registerTrader(std::vector<Message>& inbox);

    void printBook() const { book.printBook(); }
    void printMetrics() { metrics.printMetrics(); }

    void marketOpen();
    void sampleMetrics(std::uint64_t step) { metrics.sample(book, step); }

    void setSettings(const Settings& newSettings) { settings = newSettings; }

private:
    TraderNumber nextTraderNumber = 0;
    OrderId nextOrderId = 0;

    Settings settings;

    OrderBook book;
    Tracker metrics;

    std::unordered_map<TraderNumber, std::unordered_map<ClientOrderId, OrderId>> clientToOrder;
    std::unordered_map<OrderId, Owner> orderOwners;

    std::queue<Action> actionQueue;

    void placeOrder(const OrderRequest& orderRequest, TraderNumber traderNumber);
    void cancelOrder(ClientOrderId clientId, TraderNumber traderNumber);
    void modifyOrder(ClientOrderId clientId, Price newPrice, Quantity newQuantity, TraderNumber traderNumber);

    void pushPublicMessage(PublicMessage message);
    void pushPrivateMessage(PrivateMessage message, TraderNumber traderNumber);
    void pushTrackerMessage(Event event);
    void forgetOrders(OrderId orderId);
    void processAction(const Action& action);
    std::unordered_map<TraderNumber, Inbox*> inboxes;

};
#endif //RIPTIDE_EXCHANGE_H
